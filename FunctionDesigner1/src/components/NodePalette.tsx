import React, { useState } from 'react';
import { 
  Hash, Plus, Activity, Minus, Settings, 
  FunctionSquare, ChevronRight, ChevronDown, X, Tag
} from 'lucide-react';
import { NodeType, UserFunction, Node } from '../types';
import { 
  PERIODIC_FUNCS, UNARY_FUNCS, SPECIAL_FUNCS, 
  BINARY_OPS 
} from '../engine/math';
import { BUILTIN_FUNCTIONS, FILTER_FUNCTIONS } from '../engine/builtins';
import { getNodeColor, FunctionIcon, VariableLabel } from '../utils/nodeUtils';
import { Filter } from 'lucide-react';

interface NodePaletteProps {
  onDragStart: (info: any) => void;
  userFunctions: UserFunction[];
  setUserFunctions: (funcs: UserFunction[]) => void;
  functionTrees: Node[];
  filterCategoryIndex?: number;
  isCompact?: boolean;
  onSelectNode?: (info: any) => void;
  onDropNode?: () => void;
}

/**
 * A palette of available mathematical nodes that can be dragged into the function tree.
 * 
 * It categorizes nodes into Constants, Operators, Functions, etc.
 * In Python terms, this is like a library of pre-defined functions and classes.
 */
const findParams = (nodes: Node[]): string[] => {
  const params = new Set<string>();
  const traverse = (n: Node) => {
    if (n.type === 'param' && !['Condition', 'Then', 'Else'].includes(n.name)) {
      params.add(n.name);
    }
    n.children.forEach(traverse);
  };
  nodes.forEach(traverse);
  return Array.from(params).sort();
};

export const NodePalette: React.FC<NodePaletteProps> = ({ 
  onDragStart, userFunctions, setUserFunctions, functionTrees, filterCategoryIndex, 
  isCompact, onSelectNode, onDropNode 
}) => {
  const [isOver, setIsOver] = useState(false);
  const [collapsedCategories, setCollapsedCategories] = useState<Set<string>>(new Set());

  /**
   * Toggles the visibility of a category section.
   */
  const toggleCategory = (name: string) => {
    setCollapsedCategories(prev => {
      const next = new Set(prev);
      if (next.has(name)) next.delete(name);
      else next.add(name);
      return next;
    });
  };

  // Define the structure of the palette categories
  const categories = [
    { name: 'Constants', icons: <Hash size={14} />, type: 'constant' as NodeType, items: [
      { s: 'w', n: 'w' }, { s: 'x', n: 'x' }, { s: 'y', n: 'y' }, { s: 'z', n: 'z' },
      { s: 'pi', n: 'pi' }, { s: 'e', n: 'e' }, { s: 'rand', n: 'rand' }, { s: 'value', n: 'value' }
    ] },
    { name: 'Operators', icons: <Plus size={14} />, type: 'binary_op' as NodeType, items: [
      { s: '+', n: '+ plus' }, { s: '-', n: '- minus' }, { s: '*', n: '* mul' }, { s: '/', n: '/ div' }, { s: '%', n: '% mod' }, { s: '^', n: '^ pow' },
      { s: '&&', n: '&& and' }, { s: '||', n: '|| or' }, { s: '<=', n: '<= lte' }, { s: '>=', n: '>= gte' }, { s: '!=', n: '!= neq' },
      { s: '==', n: '== eq' }, { s: '>', n: '> gt' }, { s: '<', n: '< lt' },
      { s: 'if', n: 'if-else', type: 'ternary_op' }
    ] },
    { name: 'Periodic', icons: <Activity size={14} />, type: 'periodic_func' as NodeType, items: [
      { s: 'sin', n: 'sin' }, { s: 'cos', n: 'cos' }, { s: 'tan', n: 'tan' }, { s: 'asin', n: 'asin' }, { s: 'acos', n: 'acos' }, { s: 'atan', n: 'atan' }, { s: 'sinh', n: 'sinh' }, { s: 'cosh', n: 'cosh' }, { s: 'tanh', n: 'tanh' }, { s: 'asinh', n: 'asinh' }, { s: 'acosh', n: 'acosh' }, { s: 'atanh', n: 'atanh' }
    ] },
    { name: 'Unary', icons: <Minus size={14} />, type: 'unary_func' as NodeType, items: [
      { s: '-', n: '- neg' }, { s: 'log2', n: 'log2' }, { s: 'log', n: 'log' }, { s: 'ln', n: 'ln' }, { s: 'exp', n: 'exp' }, { s: 'sqrt', n: 'sqrt' }, { s: 'sign', n: 'sign' }, { s: 'rint', n: 'rint' }, { s: 'abs', n: 'abs' }, { s: 'floor', n: 'floor' }, { s: 'ceil', n: 'ceil' }
    ] },
    { name: 'Special', icons: <Settings size={14} />, type: 'special_func' as NodeType, items: [
      { s: 'min', n: 'min' }, { s: 'max', n: 'max' }, { s: 'sum', n: 'sum' }, { s: 'avg', n: 'avg' }
    ] },
    { name: 'Parameters', icons: <Tag size={14} />, type: 'param' as NodeType, items: findParams(functionTrees).map(name => ({ s: name, n: name })) },
    { name: 'Built-in', icons: <FunctionSquare size={14} />, type: 'user_func' as NodeType, items: BUILTIN_FUNCTIONS },
    { name: 'Filters', icons: <Filter size={14} />, type: 'user_func' as NodeType, items: FILTER_FUNCTIONS },
    { name: 'User', icons: <FunctionSquare size={14} />, type: 'user_func' as NodeType, items: userFunctions },
  ];

  // If a filter is applied (e.g., from mobile category selector), only show that category
  const displayedCategories = filterCategoryIndex !== undefined ? [categories[filterCategoryIndex]] : categories;

  return (
    <div 
      className={`flex flex-col h-full ${isCompact ? 'gap-2' : 'gap-4'} ${isOver ? 'bg-green-500/10 ring-2 ring-green-500/50 rounded-lg' : ''}`}
      onDragOver={(e) => {
        e.preventDefault();
        setIsOver(true);
      }}
      onDragLeave={() => setIsOver(false)}
      onDrop={(e) => {
        e.preventDefault();
        setIsOver(false);
        onDropNode?.();
      }}
    >
      {displayedCategories.map(cat => {
        const isCollapsed = collapsedCategories.has(cat.name);
        return (
          <div key={cat.name} className="flex flex-col">
            {/* Category Header */}
            {!isCompact && (
              <div 
                className="flex items-center justify-between text-zinc-400 mb-2 cursor-pointer hover:text-zinc-200 transition-colors group"
                onClick={() => toggleCategory(cat.name)}
              >
                <div className="flex items-center gap-2">
                  {cat.icons}
                  <span className="text-xs font-semibold">{cat.name}</span>
                </div>
                <div className="opacity-0 group-hover:opacity-100 transition-opacity">
                  {isCollapsed ? <ChevronRight size={12} /> : <ChevronDown size={12} />}
                </div>
              </div>
            )}
            
            {/* Category Items Grid */}
            {!isCollapsed && (
              <div className={`grid ${isCompact ? 'grid-cols-1' : 'grid-cols-2'} gap-2`}>
                {cat.type !== 'user_func' ? cat.items.map((item: any) => {
                  const itemType = item.type || cat.type;
                  const colorClass = getNodeColor(item.s, itemType);
                  const isIf = item.s === 'if';
                  return (
                    <div 
                      key={item.s}
                      draggable
                      onDragStart={(e) => {
                        e.dataTransfer.setData('text/plain', '');
                        onDragStart({ name: item.s, type: itemType });
                      }}
                      onClick={() => onSelectNode?.({ name: item.s, type: itemType })}
                      className={`border rounded ${isCompact ? 'px-2 py-1.5' : 'px-3 py-2'} text-sm font-bold hover:brightness-125 cursor-grab active:cursor-grabbing transition-all flex flex-col items-center justify-center gap-1 ${colorClass} ${isIf ? 'col-span-full mt-4' : ''}`}
                    >
                      <div className="flex items-center gap-2">
                        <FunctionIcon name={item.s} type={itemType} />
                        {cat.type === 'constant' ? (
                          <VariableLabel name={item.s} />
                        ) : (
                          <span className={`${isCompact ? 'text-xs' : 'text-sm'} font-mono font-bold`}>{item.n}</span>
                        )}
                      </div>
                    </div>
                  );
                }) : (cat.items as any[]).map((func: UserFunction) => {
                  const colorClass = getNodeColor(func.name, 'user_func', func.color);
                  const isBuiltin = func.id.startsWith('builtin_');
                  return (
                    <div key={func.id} className="relative group/userfunc">
                      <div 
                        draggable
                        onDragStart={(e) => {
                          e.dataTransfer.setData('text/plain', '');
                          onDragStart({ name: func.name, type: 'user_func', userFunc: func });
                        }}
                        onClick={() => onSelectNode?.({ name: func.name, type: 'user_func', userFunc: func })}
                        className={`border rounded ${isCompact ? 'px-2 py-1.5' : 'px-3 py-2'} text-sm font-bold hover:brightness-125 cursor-grab active:cursor-grabbing transition-all flex flex-col items-center justify-center gap-1 ${colorClass}`}
                      >
                        <div className={`${isCompact ? 'text-xs' : 'text-sm'} font-mono font-bold`}>{func.name}</div>
                        {!isCompact && func.tag && !isBuiltin && (
                          <div className="text-[10px] text-zinc-400 font-normal italic opacity-70 truncate w-full text-center">
                            {func.tag}
                          </div>
                        )}
                      </div>
                      
                      {/* Delete button for user-defined functions */}
                      {!isBuiltin && (
                        <button 
                          onClick={(e) => {
                            e.stopPropagation();
                            setUserFunctions(userFunctions.filter(f => f.id !== func.id));
                          }}
                          className="absolute -top-1 -right-1 p-1 bg-red-900 text-red-100 rounded-full opacity-0 group-hover/userfunc:opacity-100 transition-opacity shadow-lg"
                        >
                          <X size={10} />
                        </button>
                      )}
                    </div>
                  );
                })}
                
                {/* Special 'param' node in Constants category */}
                {cat.name === 'Constants' && (
                  <div 
                    draggable
                    onDragStart={(e) => {
                      e.dataTransfer.setData('text/plain', '');
                      onDragStart({ name: 'param', type: 'param' as NodeType });
                    }}
                    onClick={() => onSelectNode?.({ name: 'param', type: 'param' as NodeType })}
                    className={`border rounded ${isCompact ? 'px-2 py-1.5' : 'px-3 py-2'} text-sm font-bold hover:brightness-125 cursor-grab active:cursor-grabbing transition-all text-center col-span-full mt-4 ${getNodeColor('param', 'param')}`}
                  >
                    param
                  </div>
                )}
              </div>
            )}
          </div>
        );
      })}
    </div>
  );
};
