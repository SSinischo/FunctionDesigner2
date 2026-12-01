import React from 'react';
import { Node, NodeType, UserFunction } from '../types';
import { 
  PERIODIC_FUNCS, 
  UNARY_FUNCS, 
  BINARY_OPS 
} from '../engine/math';

/**
 * Information about a parameter found in a function tree.
 * 
 * In Python terms, this is like an argument definition in a function signature.
 */
export interface ParamInfo {
  name: string;
  tag?: string;
  defaultValue?: string | number;
}

/**
 * Recursively finds all parameter nodes in a function tree.
 * 
 * Parameters are special nodes that represent inputs to a function.
 * This is similar to scanning a Python AST for variable names.
 * 
 * @param node The current node being scanned.
 * @param parent The parent of the current node (used to check context).
 * @returns An array of unique parameter information objects.
 */
export function findParams(node: Node, parent?: Node): ParamInfo[] {
  const params: ParamInfo[] = [];
  
  // Ignore internal parameters of 'if' nodes (Condition, Then, Else)
  // because they are fixed slots, not user-defined variables.
  const isIfChild = parent?.type === 'ternary_op' && parent?.name === 'if';
  
  if (node.type === 'param' && !isIfChild) {
    const defaultValue = node.children[0]?.formula || (node.children[0]?.value !== undefined ? node.children[0].value : undefined);
    params.push({ name: node.name, tag: node.tag, defaultValue });
  }
  
  // Recursively visit all children
  node.children.forEach(c => params.push(...findParams(c, node)));
  
  // Deduplicate by name (like a Python set comprehension: {p.name for p in params})
  const seen = new Set<string>();
  return params.filter(p => {
    if (seen.has(p.name)) return false;
    seen.add(p.name);
    return true;
  });
}

/**
 * Checks if a node and all its children are in a state that can be saved as a reusable function.
 * 
 * A node is "savable" if it's fully defined (e.g., binary ops have 2 children).
 * 
 * @param node The node to check.
 * @returns True if the node is complete and valid for saving.
 */
export function isSavableNode(node: Node): boolean {
  if (node.type === 'constant') return true;
  if (node.type === 'param') return true;
  if (node.type === 'binary_op') return node.children.length >= 2 && node.children.every(isSavableNode);
  if (node.type === 'ternary_op') return node.children.length === 3 && node.children.every(isSavableNode);
  if (node.type === 'unary_func') return node.children.length === 1 && node.children.every(isSavableNode);
  if (node.type === 'periodic_func') return node.children.length === 1 && node.children.every(isSavableNode);
  if (node.type === 'special_func') return node.children.length >= 1 && node.children.every(isSavableNode);
  if (node.type === 'user_func') return node.children.every(isSavableNode);
  return false;
}

// Color mapping for different node categories
// These are Tailwind CSS classes for styling.
export const CUSTOM_COLORS: Record<string, string> = {
  amber: 'border-amber-900/50 bg-amber-900/10 text-amber-400',
  cyan: 'border-cyan-900/50 bg-cyan-900/10 text-cyan-400',
  pink: 'border-pink-900/50 bg-pink-900/10 text-pink-400',
  indigo: 'border-indigo-900/50 bg-indigo-900/10 text-indigo-400',
  orange: 'border-orange-900/50 bg-orange-900/10 text-orange-400',
  green: 'border-green-900/50 bg-green-900/10 text-green-400',
  blue: 'border-blue-900/50 bg-blue-900/10 text-blue-400',
  purple: 'border-purple-900/50 bg-purple-900/10 text-purple-400',
  red: 'border-red-900/50 bg-red-900/10 text-red-400',
  yellow: 'border-yellow-900/50 bg-yellow-900/10 text-yellow-400',
};

export const PICKER_COLORS: Record<string, string> = {
  amber: 'bg-amber-500',
  cyan: 'bg-cyan-500',
  pink: 'bg-pink-500',
  indigo: 'bg-indigo-500',
  orange: 'bg-orange-500',
  green: 'bg-green-500',
  blue: 'bg-blue-500',
  purple: 'bg-purple-500',
  red: 'bg-red-500',
  yellow: 'bg-yellow-500',
};

export type ThemeName = 'classic' | 'cyberpunk' | 'minimalist';

// Change this constant to switch themes!
export const CURRENT_THEME: ThemeName = 'classic';

interface NodeTheme {
  ternary: string;
  logic: string;
  comparison: string;
  arithmetic: string;
  factor: string;
  power: string;
  periodic: string;
  unary: string;
  special: string;
  user: string;
  param: string;
  time: string;
  frame: string;
  math: string;
  constant: string;
  default: string;
}

const THEMES: Record<ThemeName, NodeTheme> = {
  classic: {
    ternary: 'text-orange-400 border-orange-900/50 bg-orange-900/10',
    logic: 'text-purple-400 border-purple-900/50 bg-purple-900/10',
    comparison: 'text-blue-400 border-blue-900/50 bg-blue-900/10',
    arithmetic: 'text-green-400 border-green-900/50 bg-green-900/10',
    factor: 'text-yellow-400 border-yellow-900/50 bg-yellow-900/10',
    power: 'text-red-400 border-red-900/50 bg-red-900/10',
    periodic: 'text-cyan-400 border-cyan-900/50 bg-cyan-900/10',
    unary: 'text-pink-400 border-pink-900/50 bg-pink-900/10',
    special: 'text-indigo-400 border-indigo-900/50 bg-indigo-900/10',
    user: 'text-amber-400 border-amber-900/50 bg-amber-900/10',
    param: 'text-emerald-400 border-emerald-900/50 bg-emerald-900/10 font-bold',
    time: 'text-blue-300 border-blue-400 bg-blue-900/30 font-black',
    frame: 'text-purple-300 border-purple-400 bg-purple-900/30 font-black',
    math: 'text-zinc-300 border-zinc-700/30 bg-zinc-800/20',
    constant: 'text-zinc-300 border-zinc-700 bg-zinc-800',
    default: 'text-white border-zinc-800 bg-zinc-900/50',
  },
  cyberpunk: {
    ternary: 'text-lime-400 border-lime-500/50 bg-lime-500/10 shadow-[0_0_5px_rgba(163,230,53,0.2)]',
    logic: 'text-fuchsia-400 border-fuchsia-500/50 bg-fuchsia-500/10 shadow-[0_0_5px_rgba(232,121,249,0.2)]',
    comparison: 'text-sky-400 border-sky-500/50 bg-sky-500/10 shadow-[0_0_5px_rgba(56,189,248,0.2)]',
    arithmetic: 'text-emerald-400 border-emerald-500/50 bg-emerald-500/10 shadow-[0_0_5px_rgba(52,211,153,0.2)]',
    factor: 'text-yellow-300 border-yellow-400/50 bg-yellow-400/10 shadow-[0_0_5px_rgba(250,204,21,0.2)]',
    power: 'text-rose-400 border-rose-500/50 bg-rose-500/10 shadow-[0_0_5px_rgba(251,113,133,0.2)]',
    periodic: 'text-cyan-300 border-cyan-400/50 bg-cyan-400/10 shadow-[0_0_5px_rgba(34,211,238,0.2)]',
    unary: 'text-pink-300 border-pink-400/50 bg-pink-400/10 shadow-[0_0_5px_rgba(244,114,182,0.2)]',
    special: 'text-violet-400 border-violet-500/50 bg-violet-500/10 shadow-[0_0_5px_rgba(167,139,250,0.2)]',
    user: 'text-orange-400 border-orange-500/50 bg-orange-500/10 shadow-[0_0_5px_rgba(251,146,60,0.2)]',
    param: 'text-white border-white/50 bg-white/10 shadow-[0_0_10px_rgba(255,255,255,0.3)] font-black',
    time: 'text-blue-400 border-blue-500 bg-blue-500/20 font-black shadow-[0_0_5px_rgba(59,130,246,0.3)]',
    frame: 'text-purple-400 border-purple-500 bg-purple-500/20 font-black shadow-[0_0_5px_rgba(168,85,247,0.3)]',
    math: 'text-zinc-200 border-zinc-600 bg-zinc-700/50',
    constant: 'text-zinc-100 border-zinc-500 bg-zinc-600',
    default: 'text-white border-zinc-700 bg-zinc-800',
  },
  minimalist: {
    ternary: 'text-zinc-300 border-zinc-700 bg-zinc-800/50',
    logic: 'text-zinc-400 border-zinc-800 bg-zinc-900/30',
    comparison: 'text-zinc-400 border-zinc-800 bg-zinc-900/30',
    arithmetic: 'text-zinc-400 border-zinc-800 bg-zinc-900/30',
    factor: 'text-zinc-400 border-zinc-800 bg-zinc-900/30',
    power: 'text-zinc-400 border-zinc-800 bg-zinc-900/30',
    periodic: 'text-blue-400 border-blue-400/20 bg-blue-400/5',
    unary: 'text-blue-400 border-blue-400/20 bg-blue-400/5',
    special: 'text-blue-400 border-blue-400/20 bg-blue-400/5',
    user: 'text-blue-400 border-blue-400/20 bg-blue-400/5',
    param: 'text-amber-500 border-amber-500/30 bg-amber-500/5 font-bold',
    time: 'text-zinc-400 border-zinc-800 bg-zinc-900/50 font-bold',
    frame: 'text-zinc-400 border-zinc-800 bg-zinc-900/50 font-bold',
    math: 'text-zinc-500 border-zinc-800 bg-zinc-950',
    constant: 'text-zinc-500 border-zinc-800 bg-zinc-950',
    default: 'text-zinc-500 border-zinc-800 bg-zinc-950',
  }
};

/**
 * Determines the visual style (color) of a node based on its type and name.
 * 
 * @param name The name of the node (e.g., 'sin', '+').
 * @param type The category of the node.
 * @param color An optional user-defined color override.
 * @returns A string of CSS classes.
 */
export function getNodeColor(name: string, type: NodeType, color?: string) {
  if (color && CUSTOM_COLORS[color]) {
    return CUSTOM_COLORS[color];
  }

  const theme = THEMES[CURRENT_THEME];

  if (name === 'if' || type === 'ternary_op') return theme.ternary;
  
  if (type === 'binary_op') {
    const priority = BINARY_OPS[name]?.priority || 0;
    switch (priority) {
      case 1:
      case 2: return theme.logic;
      case 4: return theme.comparison;
      case 5: return theme.arithmetic;
      case 6: return theme.factor;
      case 7: return theme.power;
      default: return theme.default;
    }
  }

  switch (type) {
    case 'periodic_func': return theme.periodic;
    case 'unary_func': return theme.unary;
    case 'special_func': return theme.special;
    case 'user_func': return theme.user;
    case 'param': return theme.param;
    case 'constant': 
      if (name === 'w' || name === 'x') return theme.time;
      if (name === 'y' || name === 'z') return theme.frame;
      if (['pi', 'e', 'rand', 'value'].includes(name)) return theme.math;
      return theme.constant;
    default: return theme.default;
  }
}

export interface FormulaTheme {
  time: string;
  frame: string;
  math: string;
  func: string;
  param: string;
  number: string;
  operator: string;
  default: string;
}

const FORMULA_THEMES: Record<ThemeName, FormulaTheme> = {
  classic: {
    time: 'text-blue-400 font-bold',
    frame: 'text-purple-400 font-bold',
    math: 'text-zinc-300',
    func: 'text-cyan-300 font-bold',
    param: 'text-emerald-400 italic font-bold',
    number: 'text-zinc-400',
    operator: 'text-white font-bold',
    default: 'text-zinc-200',
  },
  cyberpunk: {
    time: 'text-blue-400 font-black drop-shadow-[0_0_2px_rgba(59,130,246,0.5)]',
    frame: 'text-purple-400 font-black drop-shadow-[0_0_2px_rgba(168,85,247,0.5)]',
    math: 'text-zinc-100',
    func: 'text-cyan-300 font-black drop-shadow-[0_0_2px_rgba(34,211,238,0.5)]',
    param: 'text-white font-black underline decoration-white/30',
    number: 'text-zinc-300',
    operator: 'text-lime-400 font-black',
    default: 'text-white',
  },
  minimalist: {
    time: 'text-zinc-400 font-bold',
    frame: 'text-zinc-400 font-bold',
    math: 'text-zinc-500',
    func: 'text-blue-400 font-bold',
    param: 'text-amber-500 font-bold',
    number: 'text-zinc-600',
    operator: 'text-zinc-300',
    default: 'text-zinc-500',
  }
};

export function getFormulaTheme(): FormulaTheme {
  return FORMULA_THEMES[CURRENT_THEME];
}

/**
 * Renders a small SVG icon representing a mathematical function's shape.
 * 
 * This is like a mini-plotter that samples the function and draws a path.
 */
export function FunctionIcon({ name, type }: { name: string, type: NodeType }) {
  if (name === '-' && type === 'binary_op') return null;
  
  const size = 24;
  const strokeWidth = 1.5;
  const color = "currentColor";

  const points: [number, number][] = [];
  const samples = 20;
  
  const isPeriodic = !!PERIODIC_FUNCS[name];
  const isUnary = !!UNARY_FUNCS[name];
  const func = PERIODIC_FUNCS[name] || UNARY_FUNCS[name];

  if (!func) return null;

  for (let i = 0; i <= samples; i++) {
    const t = i / samples;
    const x = t * 2 - 1; // -1 to 1 range
    let val = 0;
    
    if (isPeriodic) {
      val = func(x * Math.PI);
    } else {
      val = func(x);
    }

    // Normalize built-in functions that are 0-1 to -1 to 1 for the icon display
    if (['sigmoid', 's_curve', 'fade_in', 'fade_out', 'smoothstep', 'saturate', 'bias', 'gain', 'rect', 'step'].includes(name)) {
      val = val * 2 - 1;
    }

    // Clamp and normalize to 0-1 for SVG space (Y is inverted in SVG)
    if (isNaN(val) || !isFinite(val)) {
      points.push([t * 20 + 2, 12]); // Default middle if invalid
    } else {
      // Normalize val: assume range -1 to 1 for most functions
      const normalizedY = 1 - (val + 1) / 2;
      const clampedY = Math.max(0, Math.min(1, normalizedY));
      points.push([t * 20 + 2, clampedY * 20 + 2]);
    }
  }

  const path = points.map((p, i) => `${i === 0 ? 'M' : 'L'} ${p[0]} ${p[1]}`).join(' ');

  return (
    <svg width={size} height={size} viewBox="0 0 24 24" fill="none" stroke={color} strokeWidth={strokeWidth} className="opacity-60">
      {/* Grid lines (dashed background) */}
      <line x1="2" y1="12" x2="22" y2="12" stroke="currentColor" strokeWidth="0.5" strokeDasharray="1 1" className="opacity-20" />
      <line x1="12" y1="2" x2="12" y2="22" stroke="currentColor" strokeWidth="0.5" strokeDasharray="1 1" className="opacity-20" />
      <path d={path} strokeLinecap="round" strokeLinejoin="round" />
    </svg>
  );
}

/**
 * Renders a label for variables (w, x, y, z) with their ranges and meaning.
 * 
 * w, x are time-based (horizontal axis).
 * y, z are frame-based (vertical axis).
 */
export function VariableLabel({ name }: { name: string }) {
  const isTime = name === 'w' || name === 'x';
  const isFrame = name === 'y' || name === 'z';
  
  const ranges: Record<string, string> = {
    'w': '0→1',
    'x': '-1→1',
    'y': '0→1',
    'z': '-1→1'
  };

  if (!ranges[name]) return <span>{name}</span>;

  return (
    <div className="flex flex-col items-center">
      <div className="flex items-center gap-1">
        <span className={`text-sm font-bold uppercase ${isTime ? 'text-blue-400' : isFrame ? 'text-purple-400' : 'text-zinc-200'}`}>
          {name}
        </span>
        <span className={`text-[8px] px-1 rounded-sm font-bold ${isTime ? 'bg-blue-900/50 text-blue-400' : isFrame ? 'bg-purple-900/50 text-purple-400' : 'bg-zinc-800 text-zinc-500'}`}>
          {isTime ? 'TIME' : isFrame ? 'FRAME' : ''}
        </span>
      </div>
      <span className="text-[8px] text-zinc-500 font-normal leading-none">{ranges[name]}</span>
    </div>
  );
}
