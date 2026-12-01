import React, { useState, useMemo } from 'react';
import { ChevronRight, ChevronDown, Tag, Edit2, XCircle, Trash2, Sliders } from 'lucide-react';
import { Node, NodeType } from '../types';
import { BINARY_OPS } from '../engine/math';
import { getNodeColor } from '../utils/nodeUtils';

interface TreeViewProps {
  node: Node;
  selectedId: string | null;
  onSelect: (id: string) => void;
  onDrop: (targetId: string, replace: boolean, parent: boolean, rearrange: boolean) => void;
  onDragStart: (info: any) => void;
  onDelete: (id: string) => void;
  editingNodeId: string | null;
  setEditingNodeId: (id: string | null) => void;
  onUpdateConstant: (id: string, value: string) => void;
  onEditTag: (id: string) => void;
  onToggleCollapse: (id: string, recursive: boolean) => void;
  onContextMenu: (x: number, y: number, id: string) => void;
  onAddSlider?: (name: string) => void;
  heldNode: any;
  onPlaceHeldNode: (id: string) => void;
  hoveredParamName?: string | null;
  onHoverParam?: (name: string | null) => void;
  depth?: number;
  parentType?: NodeType;
  isClosed?: boolean;
}

/**
 * A recursive component that renders the hierarchical function tree.
 * 
 * It handles selection, drag-and-drop, editing, and context menus.
 * 
 * For a Python developer:
 * - This is like a recursive function that traverses a tree and returns a UI element for each node.
 * - 'props' are like function arguments.
 * - 'useState' is like a local variable that persists between recursive calls (but unique to each instance).
 */
export const TreeView: React.FC<TreeViewProps> = ({ 
  node, selectedId, onSelect, onDrop, onDragStart, onDelete, 
  editingNodeId, setEditingNodeId, onUpdateConstant, onEditTag, 
  onToggleCollapse, onContextMenu, onAddSlider, heldNode, onPlaceHeldNode, 
  hoveredParamName, onHoverParam,
  depth = 0, parentType, isClosed = false
}) => {
  // isOver: is a dragged item currently hovering over this node?
  const [isOver, setIsOver] = useState(false);
  
  // dropType: where would the item land if dropped? (parent, child, replace, rearrange)
  const [dropType, setDropType] = useState<'parent' | 'child' | 'replace' | 'rearrange' | null>(null);

  const isCollapsed = node.isCollapsed ?? false;

  // Parameters can have a "value" child. If so, we mostly care about the child's properties.
  // This is a special case for our UI logic.
  const isParamWithChild = node.type === 'param' && node.children.length > 0;
  const effectiveNode = isParamWithChild ? node.children[0] : node;

  /**
   * Calculates the total number of descendant nodes.
   * 
   * This is used to show a count when a branch is collapsed.
   * In Python: sum(1 + count(child) for child in children)
   */
  const descendantCount = useMemo(() => {
    const count = (n: Node): number => n.children.reduce((acc, c) => acc + 1 + count(c), 0);
    return count(effectiveNode);
  }, [effectiveNode]);

  const colorClass = getNodeColor(effectiveNode.name, effectiveNode.type, effectiveNode.color);

  return (
    <div className="flex flex-col">
      {/* The current node's row */}
      <div 
        draggable
        onDragStart={(e) => {
          e.stopPropagation();
          e.dataTransfer.setData('text/plain', '');
          onDragStart({ name: node.name, type: node.type, sourceNode: node });
        }}
        onMouseEnter={() => {
          if (node.type === 'param' && onHoverParam) onHoverParam(node.name);
        }}
        onMouseLeave={() => {
          if (node.type === 'param' && onHoverParam) onHoverParam(null);
        }}
        onClick={(e) => { 
          e.stopPropagation(); 
          if (heldNode) {
            onPlaceHeldNode(node.id);
          } else {
            onSelect(node.id); 
          }
        }}
        onMouseDown={(e) => { 
          e.stopPropagation(); 
          if (!heldNode) onSelect(node.id); 
        }}
        onContextMenu={(e) => {
          e.preventDefault();
          e.stopPropagation();
          onContextMenu(e.clientX, e.clientY, node.id);
        }}
        onDragOver={(e) => { 
          e.preventDefault(); 
          setIsOver(true); 
          
          const rect = e.currentTarget.getBoundingClientRect();
          const y = e.clientY - rect.top;
          const h = rect.height;
          
          // Determine the drop type based on mouse position and modifier keys
          if (e.altKey) {
            setDropType('rearrange');
          } else if (y < h * 0.2) {
            setDropType('parent');
          } else if (y > h * 0.8) {
            setDropType('child');
          } else {
            setDropType('replace');
          }
        }}
        onDragLeave={() => {
          setIsOver(false);
          setDropType(null);
        }}
        onDrop={(e) => {
          e.preventDefault();
          e.stopPropagation();
          setIsOver(false);
          const type = dropType;
          setDropType(null);
          
          // Execute the drop action based on the determined type
          if (type === 'rearrange') {
            onDrop(node.id, false, false, true);
          } else if (type === 'parent') {
            onDrop(node.id, false, true, false);
          } else if (type === 'child') {
            onDrop(node.id, false, false, false);
          } else {
            onDrop(node.id, true, false, false);
          }
        }}
        onDoubleClick={(e) => {
          e.stopPropagation();
          // Allow inline editing for certain node types
          if (effectiveNode.name === 'value' || effectiveNode.type === 'constant' || effectiveNode.type === 'param') {
            setEditingNodeId(effectiveNode.id);
          }
        }}
        className={`
          group flex items-center gap-2 px-2 py-1 rounded cursor-pointer transition-all border relative
          ${selectedId === node.id ? 'brightness-125 ring-1 ring-white/20 shadow-lg' : 'hover:brightness-110 opacity-80 hover:opacity-100'}
          ${isOver ? 'ring-1 ring-green-500/50' : ''}
          ${node.type === 'param' && hoveredParamName === node.name ? 'ring-2 ring-orange-500/80 bg-orange-500/10 shadow-[0_0_15px_rgba(249,115,22,0.3)]' : ''}
          ${colorClass}
          ${isParamWithChild ? 'border-l-4 border-l-orange-500/50' : ''}
          ${isClosed ? 'opacity-60 grayscale-[0.3]' : ''}
        `}
        style={{ marginLeft: `${depth * 16}px` }}
      >
        {/* Visual indicators for drop targets */}
        {isOver && dropType && (
          <div className={`absolute inset-0 pointer-events-none flex items-center justify-center z-10`}>
            {dropType === 'parent' && <div className="absolute top-0 left-0 right-0 h-1 bg-green-500 shadow-[0_0_12px_rgba(34,197,94,1)]" />}
            {dropType === 'child' && <div className="absolute bottom-0 left-0 right-0 h-1 bg-green-500 shadow-[0_0_12px_rgba(34,197,94,1)]" />}
            {dropType === 'replace' && <div className="absolute inset-0 bg-green-500/20 border-2 border-green-500 shadow-[inset_0_0_12px_rgba(34,197,94,0.5)] rounded" />}
            {dropType === 'rearrange' && <div className="absolute left-0 right-0 h-1 bg-blue-500 shadow-[0_0_12px_rgba(59,130,246,1)]" />}
            
            <div className="bg-zinc-900 text-[10px] font-bold uppercase px-2 py-0.5 rounded border border-zinc-600 text-white shadow-2xl scale-110">
              {dropType === 'replace' && node.type === 'param' ? 'set value' : dropType}
            </div>
          </div>
        )}
        
        {/* Collapse toggle button */}
        <div onClick={(e) => { e.stopPropagation(); onToggleCollapse(node.id, e.shiftKey); }} className="hover:text-white transition-colors">
          {effectiveNode.children.length > 0 ? (
            isCollapsed ? <ChevronRight size={14} /> : <ChevronDown size={14} />
          ) : (
            <div className="w-[14px]" />
          )}
        </div>
        
        {/* Node Content (Label or Input) */}
        <div className="flex-1 flex items-center gap-2 min-w-0">
          {editingNodeId === effectiveNode.id ? (
            <input 
              autoFocus
              defaultValue={effectiveNode.name === 'value' ? '' : effectiveNode.name}
              onBlur={(e) => onUpdateConstant(effectiveNode.id, e.target.value)}
              onKeyDown={(e) => {
                if (e.key === 'Enter') onUpdateConstant(effectiveNode.id, (e.target as HTMLInputElement).value);
                if (e.key === 'Escape') setEditingNodeId(null);
              }}
              className="bg-zinc-800 border border-green-500 rounded px-1 text-sm font-mono outline-none w-20 text-white"
            />
          ) : (
            <div className="flex items-center gap-2 truncate">
              {isParamWithChild ? (
                <>
                  <span className="text-sm font-mono font-bold text-orange-400 shrink-0">
                    {node.name}
                  </span>
                  <span className="text-xs text-zinc-600 shrink-0">=</span>
                  <span className="text-sm font-mono font-bold truncate">
                    {effectiveNode.name}
                  </span>
                </>
              ) : (
                <span className={`text-sm font-mono font-bold ${effectiveNode.type === 'param' ? 'text-orange-400' : ''}`}>
                  {effectiveNode.type === 'param' ? (
                    isClosed ? `[${effectiveNode.name}]` : effectiveNode.name
                  ) : effectiveNode.name}
                </span>
              )}

              {effectiveNode.type === 'param' && !isParamWithChild && effectiveNode.value !== undefined && (
                <span className="text-xs text-zinc-500 font-mono">
                  = {effectiveNode.value.toFixed(2)}
                </span>
              )}
              {effectiveNode.type === 'binary_op' && BINARY_OPS[effectiveNode.name] && (
                <span className="text-[10px] text-zinc-500 font-normal uppercase tracking-wider">
                  {BINARY_OPS[effectiveNode.name].label}
                </span>
              )}
              {effectiveNode.type === 'ternary_op' && effectiveNode.name === 'if' && (
                <span className="text-[10px] text-zinc-500 font-normal uppercase tracking-wider">
                  ternary
                </span>
              )}
              {effectiveNode.type === 'param' && ['Condition', 'Then', 'Else'].includes(effectiveNode.name) && (
                <span className="text-[8px] bg-zinc-800 text-zinc-400 px-1 rounded border border-zinc-700 uppercase font-bold">
                  {effectiveNode.name === 'Condition' ? 'IF' : effectiveNode.name === 'Then' ? 'THEN' : 'ELSE'}
                </span>
              )}
              {!isCollapsed && (effectiveNode.tag || (isParamWithChild && (node.tag || node.defaultTag))) && (
                <span className="text-[10px] text-zinc-400 italic font-normal truncate opacity-60">
                  {effectiveNode.tag || (isParamWithChild ? (node.tag || node.defaultTag) : '')}
                </span>
              )}
              {isCollapsed && (
                <div className="flex items-center gap-2">
                  {(effectiveNode.tag || (isParamWithChild && (node.tag || node.defaultTag))) && (
                    <span className="text-[10px] text-zinc-400 italic font-normal opacity-60">
                      {effectiveNode.tag || (isParamWithChild ? (node.tag || node.defaultTag) : '')}
                    </span>
                  )}
                  {descendantCount > 0 && <span className="text-zinc-500 font-normal text-sm">({descendantCount})</span>}
                </div>
              )}
            </div>
          )}
        </div>

        {/* Action Buttons (Visible on hover) */}
        <div className="flex items-center gap-2 shrink-0">
          <div className="w-4 flex justify-center">
            {/* Validation status indicator */}
            {(!effectiveNode.isValid || effectiveNode.isParamMissing) && (
              <div 
                className={`w-2 h-2 rounded-full shrink-0 ${effectiveNode.isParamMissing ? 'bg-yellow-500' : (effectiveNode.errorType === 'self' ? 'bg-red-500' : 'bg-zinc-500')}`} 
                title={effectiveNode.isParamMissing ? 'Missing Parameters' : (effectiveNode.errorType === 'self' ? 'Invalid Node' : 'Invalid Child')} 
              />
            )}
          </div>
          <div className="flex gap-1 items-center min-w-[80px] justify-end opacity-100 md:opacity-0 md:group-hover:opacity-100 transition-opacity">
            <button onClick={(e) => { e.stopPropagation(); onEditTag(effectiveNode.id); }} className="p-1 hover:text-white" title="Add Tag"><Tag size={12} /></button>
            {node.type === 'param' && onAddSlider && (
              <button 
                onClick={(e) => { e.stopPropagation(); onAddSlider(node.name); }} 
                className="p-1 hover:text-white" 
                title="Add Slider"
              >
                <Sliders size={12} />
              </button>
            )}
            {(effectiveNode.name === 'value' || effectiveNode.type === 'constant' || effectiveNode.type === 'param') && (
              <button onClick={() => setEditingNodeId(effectiveNode.id)} className="p-1 hover:text-white"><Edit2 size={12} /></button>
            )}
            {isParamWithChild && (
              <button 
                onClick={(e) => { e.stopPropagation(); onDelete(effectiveNode.id); }} 
                className="p-1 text-orange-400/50 hover:text-orange-400 transition-colors" 
                title="Clear Parameter Value"
              >
                <XCircle size={12} />
              </button>
            )}
            {!node.isLocked && (
              <button onClick={(e) => { e.stopPropagation(); onDelete(node.id); }} className="p-1 hover:text-red-400"><Trash2 size={12} /></button>
            )}
          </div>
        </div>
      </div>
      
      {/* Recursive rendering of children */}
      {!isCollapsed && effectiveNode.children.map((child: Node) => (
        <TreeView 
          key={child.id} 
          node={child} 
          selectedId={selectedId} 
          onSelect={onSelect} 
          onDrop={onDrop}
          onDragStart={onDragStart}
          onDelete={onDelete}
          editingNodeId={editingNodeId}
          setEditingNodeId={setEditingNodeId}
          onUpdateConstant={onUpdateConstant}
          onEditTag={onEditTag}
          onToggleCollapse={onToggleCollapse}
          onContextMenu={onContextMenu}
          onAddSlider={onAddSlider}
          heldNode={heldNode}
          onPlaceHeldNode={onPlaceHeldNode}
          hoveredParamName={hoveredParamName}
          onHoverParam={onHoverParam}
          depth={depth + 1} 
          parentType={effectiveNode.type}
          isClosed={isClosed || effectiveNode.type === 'user_func'}
        />
      ))}
    </div>
  );
};
