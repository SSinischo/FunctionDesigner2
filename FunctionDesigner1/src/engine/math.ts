import FFT from 'fft.js';
import { Node, NodeType, RESOLUTION_X, RESOLUTION_Y, UserFunction } from '../types';

// Precalculate random values for 'rand' constant
const RAND_VALUES = new Float32Array(RESOLUTION_X);
for (let i = 0; i < RESOLUTION_X; i++) {
  RAND_VALUES[i] = Math.random() * 2 - 1;
}

export const BINARY_OPS: Record<string, { priority: number; label: string; func: (a: number, b: number) => number }> = {
  '&&': { priority: 1, label: 'and', func: (a, b) => (a !== 0 && b !== 0 ? 1 : 0) },
  '||': { priority: 2, label: 'or', func: (a, b) => (a !== 0 || b !== 0 ? 1 : 0) },
  '<=': { priority: 4, label: 'lte', func: (a, b) => (a <= b ? 1 : 0) },
  '>=': { priority: 4, label: 'gte', func: (a, b) => (a >= b ? 1 : 0) },
  '!=': { priority: 4, label: 'neq', func: (a, b) => (a !== b ? 1 : 0) },
  '==': { priority: 4, label: 'eq', func: (a, b) => (a === b ? 1 : 0) },
  '>': { priority: 4, label: 'gt', func: (a, b) => (a > b ? 1 : 0) },
  '<': { priority: 4, label: 'lt', func: (a, b) => (a < b ? 1 : 0) },
  '+': { priority: 5, label: 'plus', func: (a, b) => a + b },
  '-': { priority: 5, label: 'minus', func: (a, b) => a - b },
  '*': { priority: 6, label: 'mul', func: (a, b) => a * b },
  '/': { priority: 6, label: 'div', func: (a, b) => (b === 0 ? 0 : a / b) },
  '%': { priority: 6, label: 'mod', func: (a, b) => (b === 0 ? 0 : a % b) },
  '^': { priority: 7, label: 'pow', func: (a, b) => Math.pow(a, b) },
};

export const PERIODIC_FUNCS: Record<string, (x: number) => number> = {
  sin: Math.sin,
  cos: Math.cos,
  tan: Math.tan,
  asin: Math.asin,
  acos: Math.acos,
  atan: Math.atan,
  sinh: Math.sinh,
  cosh: Math.cosh,
  tanh: Math.tanh,
  asinh: Math.asinh,
  acosh: Math.acosh,
  atanh: Math.atanh,
};

export const UNARY_FUNCS: Record<string, (x: number) => number> = {
  '-': (x) => -x,
  log2: Math.log2,
  log: Math.log10,
  ln: Math.log,
  exp: Math.exp,
  sqrt: Math.sqrt,
  sign: Math.sign,
  rint: Math.round,
  abs: Math.abs,
  floor: Math.floor,
  ceil: Math.ceil,
};

export const SPECIAL_FUNCS: Record<string, (args: number[]) => number> = {
  min: (args) => Math.min(...args),
  max: (args) => Math.max(...args),
  sum: (args) => args.reduce((a, b) => a + b, 0),
  avg: (args) => args.reduce((a, b) => a + b, 0) / args.length,
};

export const DEFAULT_CHILDREN: Record<string, string> = {};

export function validateNode(node: Node): boolean {
  if (node.type === 'constant') {
    const knownConstants = ['pi', 'e', 'w', 'x', 'y', 'z', 'rand', 'value'];
    const val = parseFloat(node.name);
    return node.children.length === 0 && (!isNaN(val) || knownConstants.includes(node.name));
  }
  if (node.type === 'param') {
    return node.children.length === 1;
  }
  
  if (node.type === 'binary_op') {
    return node.children.length >= 2;
  }
  
  if (node.type === 'ternary_op') {
    return node.children.length === 3;
  }
  
  if (node.type === 'periodic_func' || node.type === 'unary_func') {
    return node.children.length === 1;
  }
  
  if (node.type === 'special_func') {
    return node.children.length >= 1;
  }

  if (node.type === 'user_func') {
    const pNames = (node as any).paramNames;
    return !!pNames && node.children.length === pNames.length;
  }

  return false;
}

function getPriority(node: Node): number {
  if (node.type === 'binary_op') return BINARY_OPS[node.name]?.priority || 0;
  if (node.type === 'unary_func' || (node.type === 'periodic_func' && node.name === '-')) return 8;
  if (node.type === 'ternary_op') return 0.5;
  if (node.type === 'param' && node.children.length > 0) return getPriority(node.children[0]);
  return 10; // Constants, functions, etc.
}

export function compileFormula(node: Node): string {
  switch (node.type) {
    case 'constant':
      return node.name;
    case 'param': {
      if (node.children.length > 0) return compileFormula(node.children[0]);
      const label = node.value !== undefined ? `${node.name}:${node.value.toFixed(2)}` : node.name;
      return `\u200B${label}\u200B`;
    }
    case 'binary_op': {
      const op = node.name;
      const opPriority = BINARY_OPS[op]?.priority || 0;
      const isCommutative = op === '+' || op === '*';
      
      const childFormulas = node.children.map((c, i) => {
        const f = compileFormula(c);
        const childPriority = getPriority(c);
        
        // Add parentheses if child is lower priority
        // Or if same priority and it's a non-commutative right child (for left-associative ops)
        // Or if same priority and it's a left child (for right-associative ops like ^)
        let needsParens = childPriority < opPriority;
        if (!needsParens && childPriority === opPriority) {
          if (op === '^') {
            if (i === 0) needsParens = true; // (a^b)^c
          } else if (!isCommutative && i > 0) {
            needsParens = true; // a-(b-c) or a/(b/c)
          }
        }

        if (needsParens) return `(${f})`;
        return f || '?';
      });
      if (childFormulas.length === 0) return `?${op}?`;
      if (childFormulas.length === 1) return `${childFormulas[0]}${op}?`;
      return childFormulas.join(op);
    }
    case 'ternary_op': {
      if (node.name === 'if') {
        const cond = node.children[0] ? compileFormula(node.children[0]) : '?';
        const then = node.children[1] ? compileFormula(node.children[1]) : '?';
        const els = node.children[2] ? compileFormula(node.children[2]) : '?';
        return `${cond}?${then}:${els}`;
      }
      return '';
    }
    case 'periodic_func':
    case 'unary_func':
      if (node.name === '-') {
        const child = node.children[0];
        const f = child ? compileFormula(child) : '?';
        const childPriority = child ? getPriority(child) : 10;
        if (childPriority < 8) return `-(${f})`;
        return `-${f}`;
      }
      return `${node.name}(${node.children.length > 0 ? compileFormula(node.children[0]) : ''})`;
    case 'special_func':
      return `${node.name}(${node.children.map(compileFormula).join(',')})`;
    case 'user_func': {
      const root = (node as any).userFuncRoot;
      const pNames = (node as any).paramNames;
      if (root && pNames) {
        const getSubPriority = (n: Node): number => {
          if (n.type === 'param') {
            const idx = pNames.indexOf(n.name);
            if (idx !== -1) {
              const child = node.children[idx];
              return child ? getPriority(child) : 10;
            }
          }
          return getPriority(n);
        };

        const compileWithSubs = (n: Node): string => {
          if (n.type === 'param') {
            const idx = pNames.indexOf(n.name);
            if (idx !== -1) {
              const child = node.children[idx];
              if (child) return compileFormula(child);
              const label = n.value !== undefined ? `${n.name}:${n.value.toFixed(2)}` : n.name;
              return `\u200B${label}\u200B`;
            }
          }
          
          switch (n.type) {
            case 'constant': return n.name;
            case 'param': {
              if (n.children.length > 0) return compileWithSubs(n.children[0]);
              const label = n.value !== undefined ? `${n.name}:${n.value.toFixed(2)}` : n.name;
              return `\u200B${label}\u200B`;
            }
            case 'binary_op': {
              const op = n.name;
              const opPriority = BINARY_OPS[op]?.priority || 0;
              const isCommutative = op === '+' || op === '*';

              const childFormulas = n.children.map((c, i) => {
                const f = compileWithSubs(c);
                const childPriority = getSubPriority(c);
                
                let needsParens = childPriority < opPriority;
                if (!needsParens && childPriority === opPriority) {
                  if (op === '^') {
                    if (i === 0) needsParens = true;
                  } else if (!isCommutative && i > 0) {
                    needsParens = true;
                  }
                }

                if (needsParens) return `(${f})`;
                return f || '?';
              });
              return childFormulas.join(op);
            }
            case 'ternary_op': {
              if (n.name === 'if') {
                const cond = n.children[0] ? compileWithSubs(n.children[0]) : '?';
                const then = n.children[1] ? compileWithSubs(n.children[1]) : '?';
                const els = n.children[2] ? compileWithSubs(n.children[2]) : '?';
                return `${cond}?${then}:${els}`;
              }
              return '';
            }
            case 'periodic_func':
            case 'unary_func':
              if (n.name === '-') {
                const child = n.children[0];
                const f = child ? compileWithSubs(child) : '?';
                const childPriority = child ? getSubPriority(child) : 10;
                if (childPriority < 8) return `-(${f})`;
                return `-${f}`;
              }
              return `${n.name}(${n.children.length > 0 ? compileWithSubs(n.children[0]) : ''})`;
            case 'special_func':
              return `${n.name}(${n.children.map(compileWithSubs).join(',')})`;
            case 'user_func':
              return compileFormula(n); 
            default: return '';
          }
        };
        
        return `\u200B${compileWithSubs(root)}\u200B`;
      }
      return node.name;
    }
    default:
      return '';
  }
}

export function duplicateNode(node: Node): Node {
  const newNode = {
    ...node,
    id: Math.random().toString(36).substr(2, 9),
    children: node.children.map(duplicateNode)
  };
  // Preserve extra properties for user functions
  if (node.type === 'user_func') {
    (newNode as any).userFuncRoot = (node as any).userFuncRoot;
    (newNode as any).paramNames = (node as any).paramNames;
  }
  return newNode;
}

function collectParamValues(node: Node, map: Record<string, Node>) {
  if (node.type === 'param' && node.children.length > 0) {
    if (!map[node.name]) map[node.name] = node.children[0];
  }
  node.children.forEach(c => collectParamValues(c, map));
}

export function evaluateNode(node: Node): Float32Array[] {
  const data: Float32Array[] = Array.from({ length: RESOLUTION_Y }, () => new Float32Array(RESOLUTION_X));
  const sharedParams: Record<string, Node> = {};
  collectParamValues(node, sharedParams);

  for (let yIdx = 0; yIdx < RESOLUTION_Y; yIdx++) {
    const y = yIdx / (RESOLUTION_Y - 1);
    const z = y * 2 - 1;

    for (let xIdx = 0; xIdx < RESOLUTION_X; xIdx++) {
      const w = xIdx / (RESOLUTION_X - 1);
      const x = w * 2 - 1;
      
      data[yIdx][xIdx] = evaluateAtPoint(node, x, w, y, z, xIdx, {}, sharedParams);
    }
  }

  return data;
}

function evaluateAtPoint(node: Node, x: number, w: number, y: number, z: number, xIdx: number, params: Record<string, number> = {}, sharedParams: Record<string, Node> = {}): number {
  if (node.type === 'constant') {
    switch (node.name) {
      case 'pi': return Math.PI;
      case 'e': return Math.E;
      case 'w': return w;
      case 'x': return x;
      case 'y': return y;
      case 'z': return z;
      case 'rand': return RAND_VALUES[xIdx];
      default: return node.value ?? parseFloat(node.name) ?? 0;
    }
  }

  if (node.type === 'param') {
    if (params[node.name] !== undefined) return params[node.name];
    if (node.children.length > 0) {
      return evaluateAtPoint(node.children[0], x, w, y, z, xIdx, params, sharedParams);
    }
    if (sharedParams[node.name]) {
      return evaluateAtPoint(sharedParams[node.name], x, w, y, z, xIdx, params, sharedParams);
    }
    return node.value ?? 0;
  }

  if (node.type === 'user_func') {
    const args = node.children.map(c => evaluateAtPoint(c, x, w, y, z, xIdx, params, sharedParams));
    const root = (node as any).userFuncRoot;
    const pNames = (node as any).paramNames;
    if (root && pNames) {
      const newParams = { ...params };
      pNames.forEach((name: string, i: number) => {
        newParams[name] = args[i] ?? 0;
      });
      return evaluateAtPoint(root, x, w, y, z, xIdx, newParams, sharedParams);
    }
    return 0;
  }

  const childValues = node.children.map(c => evaluateAtPoint(c, x, w, y, z, xIdx, params, sharedParams));

  if (node.type === 'binary_op') {
    const op = BINARY_OPS[node.name];
    if (!op) return 0;
    return childValues.reduce((acc, val) => op.func(acc, val));
  }

  if (node.type === 'ternary_op') {
    if (node.name === 'if') {
      return childValues[0] !== 0 ? childValues[1] : childValues[2];
    }
    return 0;
  }

  if (node.type === 'periodic_func') {
    const func = PERIODIC_FUNCS[node.name];
    return func ? func(childValues[0]) : 0;
  }

  if (node.type === 'unary_func') {
    const func = UNARY_FUNCS[node.name];
    return func ? func(childValues[0]) : 0;
  }

  if (node.type === 'special_func') {
    const func = SPECIAL_FUNCS[node.name];
    return func ? func(childValues) : 0;
  }

  return 0;
}

export function parseFormula(formula: string, userFunctions: UserFunction[] = [], opaqueNodes: Map<string, Node> = new Map()): Node | null {
  if (!formula.trim()) return null;

  // Tokenize: numbers, identifiers, or operators
  const tokens = formula.match(/([0-9]*\.?[0-9]+)|([a-zA-Z_][a-zA-Z0-9._]*)|(\+\+|--|&&|\|\||<=|>=|!=|==|[+\-*/^<>()&|,!?: \u200B])/g) || [];
  const filteredTokens: string[] = [];
  
  // Implicit multiplication insertion
  let insideOpaque = false;
  for (let i = 0; i < tokens.length; i++) {
    const t = tokens[i];
    
    if (t === '\u200B') {
      if (!insideOpaque && filteredTokens.length > 0) {
        const prev = filteredTokens[filteredTokens.length - 1];
        const isPrevOperand = prev === ')' || /^[0-9.]/.test(prev) || /^[a-zA-Z_]/.test(prev);
        if (isPrevOperand) filteredTokens.push('*');
      }
      insideOpaque = !insideOpaque;
      filteredTokens.push(t);
      continue;
    }

    if (!t || t.trim() === '') continue;
    
    if (filteredTokens.length > 0 && !insideOpaque) {
      const prev = filteredTokens[filteredTokens.length - 1];
      const isPrevOperand = prev === ')' || /^[0-9.]/.test(prev) || /^[a-zA-Z_]/.test(prev) || prev === '\u200B';
      const isCurrOperand = t === '(' || /^[0-9.]/.test(t) || /^[a-zA-Z_]/.test(t);
      
      if (isPrevOperand && isCurrOperand) {
        const isFunctionCall = /^[a-zA-Z_]/.test(prev) && t === '(';
        if (!isFunctionCall) {
          filteredTokens.push('*');
        }
      }
    }
    filteredTokens.push(t);
  }

  let pos = 0;
  const userFuncMap = new Map(userFunctions.map(f => [f.name, f]));

  function parseExpression(priority = 0): Node | null {
    let left = parsePrimary();
    if (!left) return null;

    while (pos < filteredTokens.length) {
      const op = filteredTokens[pos];
      
      // Ternary operator has lowest priority
      if (op === '?') {
        if (priority >= 1) break;
        pos++;
        const thenBranch = parseExpression(0);
        if (filteredTokens[pos] === ':') pos++;
        const elseBranch = parseExpression(0);
        
        const ifNode = createNode('if', 'ternary_op');
        ifNode.children = [
          createNode('Condition', 'param'),
          createNode('Then', 'param'),
          createNode('Else', 'param')
        ];
        ifNode.children[0].children = left ? [left] : [];
        ifNode.children[1].children = thenBranch ? [thenBranch] : [];
        ifNode.children[2].children = elseBranch ? [elseBranch] : [];
        ifNode.children.forEach(c => c.isLocked = true);
        left = ifNode;
        continue;
      }

      if (!BINARY_OPS[op]) break;
      if (BINARY_OPS[op].priority <= priority) break;

      pos++;
      const right = parseExpression(BINARY_OPS[op].priority);
      if (!right) return left;

      if (left.type === 'binary_op' && left.name === op) {
        left.children.push(right);
      } else {
        const newNode = createNode(op, 'binary_op');
        newNode.children = [left, right];
        left = newNode;
      }
    }
    return left;
  }

  function parsePrimary(): Node | null {
    const token = filteredTokens[pos++];
    if (!token) return null;

    if (token === '\u200B') {
      let content = '';
      while (pos < filteredTokens.length && filteredTokens[pos] !== '\u200B') {
        content += filteredTokens[pos++];
      }
      if (filteredTokens[pos] === '\u200B') pos++;
      
      const opaque = opaqueNodes.get(content);
      if (opaque) return duplicateNode(opaque);
      
      // Handle param with value "name:value"
      if (content.includes(':')) {
        const [name, valStr] = content.split(':');
        const val = parseFloat(valStr);
        return createNode(name, 'param', isNaN(val) ? undefined : val);
      }

      return parseFormula(content, userFunctions, opaqueNodes);
    }

    if (token === '(') {
      const node = parseExpression();
      if (filteredTokens[pos] === ')') pos++;
      return node;
    }

    if (token === '-') {
      const node = parsePrimary();
      if (!node) return null;
      // If the node is a constant number, just negate its value and name
      if (node.type === 'constant' && !isNaN(parseFloat(node.name))) {
        const val = parseFloat(node.name);
        return { ...node, name: `-${node.name}`, value: -val, formula: `-${node.name}` };
      }
      const neg = createNode('-', 'unary_func');
      neg.children = [node];
      return neg;
    }

    // Check if it's a function
    const isBuiltin = PERIODIC_FUNCS[token] || UNARY_FUNCS[token] || SPECIAL_FUNCS[token] || token === 'pow';
    const userFunc = userFuncMap.get(token);

    if (isBuiltin || userFunc) {
      let node: Node;
      if (userFunc) {
        node = createNode(token, 'user_func', undefined, userFunc);
      } else if (token === 'pow') {
        node = createNode('^', 'binary_op');
      } else {
        const type: NodeType = PERIODIC_FUNCS[token] ? 'periodic_func' : UNARY_FUNCS[token] ? 'unary_func' : 'special_func';
        node = createNode(token, type);
      }
      
      if (filteredTokens[pos] === '(') {
        pos++;
        const args: Node[] = [];
        while (pos < filteredTokens.length && filteredTokens[pos] !== ')') {
          const arg = parseExpression();
          if (arg) args.push(arg);
          if (filteredTokens[pos] === ',') pos++;
        }
        if (filteredTokens[pos] === ')') pos++;
        
        if (userFunc) {
          node.children = node.children.map((pNode, i) => ({
            ...pNode,
            children: args[i] ? [args[i]] : pNode.children
          }));
        } else if (token === 'pow' && args.length === 2) {
          node.children = [args[0], args[1]];
        } else {
          node.children = args;
        }
      }
      return node;
    }

    const knownConstants = ['pi', 'e', 'w', 'x', 'y', 'z', 'rand'];
    const val = parseFloat(token);
    
    if (!isNaN(val) || knownConstants.includes(token)) {
      return createNode(token, 'constant', isNaN(val) ? undefined : val);
    }

    if (/^[a-zA-Z_][a-zA-Z0-9._]*$/.test(token)) {
      return createNode(token, 'param');
    }

    return null;
  }

  try {
    const root = parseExpression();
    if (pos < filteredTokens.length) return null;
    return root ? updateNodeRecursive(root) : null;
  } catch (e) {
    return null;
  }
}

export function createNode(name: string, type: NodeType, value?: number, userFunc?: UserFunction): Node {
  const node: Node = {
    id: Math.random().toString(36).substr(2, 9),
    type,
    name,
    value,
    children: [],
    isValid: type === 'constant' || type === 'param',
    formula: type === 'constant' ? name : '',
    isCollapsed: false,
  };

  if (type === 'user_func' && userFunc) {
    // A closed AST: we use the userFunc's root but wrap it.
    // The children of this node will be the params of the user function.
    node.formula = userFunc.root.formula;
    node.tag = userFunc.tag;
    node.color = userFunc.color;
    (node as any).userFuncRoot = userFunc.root;
    (node as any).paramNames = userFunc.params;
    node.children = userFunc.params.map((pName, i) => {
      const defaultValue = userFunc.defaultParams?.[i];
      const paramNode = createNode(pName, 'param');
      if (defaultValue !== undefined) {
        let valNode: Node | null = null;
        if (typeof defaultValue === 'string') {
          valNode = parseFormula(defaultValue);
          if (!valNode) {
            const num = parseFloat(defaultValue);
            valNode = createNode(defaultValue, 'constant', isNaN(num) ? undefined : num);
          }
        } else {
          valNode = createNode(defaultValue.toString(), 'constant', defaultValue);
        }
        if (valNode) {
          paramNode.children = [valNode];
          paramNode.isValid = true;
        }
      }
      return {
        ...paramNode,
        name: pName,
        defaultTag: userFunc.paramTags?.[i],
        isLocked: true
      };
    });
  }

  if (type === 'ternary_op' && name === 'if') {
    const cond = createNode('Condition', 'param');
    const then = createNode('Then', 'param');
    const els = createNode('Else', 'param');
    cond.isLocked = true;
    then.isLocked = true;
    els.isLocked = true;
    node.children = [cond, then, els];
  }

  if ((type === 'periodic_func' || type === 'unary_func') && DEFAULT_CHILDREN[name]) {
    const defaultChild = parseFormula(DEFAULT_CHILDREN[name]);
    if (defaultChild) {
      node.children = [defaultChild];
    }
  }

  return node;
}

export function updateNodeRecursive(node: Node): Node {
  const children = node.children.map(updateNodeRecursive);
  const selfValid = validateNode({ ...node, children });
  
  // A node is "param missing" if it's a param with no children,
  // or if all its invalidity comes from children being param missing.
  let isParamMissing = false;
  if (node.type === 'param' && children.length === 0) {
    isParamMissing = true;
  } else if (selfValid) {
    isParamMissing = children.some(c => c.isParamMissing) && children.every(c => c.isValid || c.isParamMissing);
  }

  const isValid = selfValid && children.every(c => c.isValid);
  const formula = compileFormula({ ...node, children });
  
  let errorType: 'self' | 'child' | undefined;
  if (!isValid && !isParamMissing) {
    if (!selfValid) errorType = 'self';
    else errorType = 'child';
  }

  const newNode = {
    ...node,
    children,
    isValid,
    isParamMissing,
    errorType,
    formula,
  };

  // Preserve extra properties
  if (node.type === 'user_func') {
    (newNode as any).userFuncRoot = (node as any).userFuncRoot;
    (newNode as any).paramNames = (node as any).paramNames;
  } else if (node.type === 'param') {
    (newNode as any).isLocked = (node as any).isLocked;
  }

  return newNode;
}

// Audio Engine
export function createPeriodicWaveFromData(ctx: AudioContext, data: Float32Array) {
  const n = data.length;
  const fft = new FFT(n);
  const out = fft.createComplexArray();
  
  // Apply a small window to the edges to reduce wrap-around artifacts
  // This "blends" the edges as requested.
  const windowedData = new Float32Array(n);
  const fadeSize = Math.floor(n * 0.05); // 5% fade at each end
  for (let i = 0; i < n; i++) {
    let multiplier = 1;
    if (i < fadeSize) {
      multiplier = 0.5 * (1 - Math.cos((Math.PI * i) / fadeSize));
    } else if (i > n - fadeSize) {
      multiplier = 0.5 * (1 - Math.cos((Math.PI * (n - i)) / fadeSize));
    }
    windowedData[i] = data[i] * multiplier;
  }

  // Prepare input for FFT (complex array: [real, imag, real, imag, ...])
  const input = fft.createComplexArray();
  for (let i = 0; i < n; i++) {
    input[2 * i] = windowedData[i];
    input[2 * i + 1] = 0;
  }
  
  fft.transform(out, input);
  
  const real = new Float32Array(n / 2 + 1);
  const imag = new Float32Array(n / 2 + 1);
  
  // FFT output is [real0, imag0, real1, imag1, ..., real(N/2), imag(N/2), ...]
  for (let k = 0; k <= n / 2; k++) {
    real[k] = out[2 * k] / n;
    imag[k] = -out[2 * k + 1] / n;
  }
  
  return ctx.createPeriodicWave(real, imag, { disableNormalization: false });
}
