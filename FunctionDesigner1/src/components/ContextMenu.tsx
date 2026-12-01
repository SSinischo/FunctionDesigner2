import React from 'react';
import { Copy, Scissors, ClipboardPaste, ChevronRight, Plus, RotateCcw, Maximize2 } from 'lucide-react';
import { Node } from '../types';

interface ContextMenuProps {
  x: number;
  y: number;
  onClose: () => void;
  onAction: (action: string) => void;
  node: Node;
  clipboard: Node | null;
}

/**
 * A custom right-click context menu for nodes in the tree.
 * 
 * This provides common actions like copy, cut, paste, and structural transformations.
 * In Python terms, this is like a dynamic menu based on the context of an object.
 */
export const ContextMenu: React.FC<ContextMenuProps> = ({ x, y, onClose, onAction, node, clipboard }) => {
  return (
    <div 
      className="fixed bg-zinc-900 border border-zinc-800 rounded shadow-2xl z-[100] py-1 w-48 overflow-hidden"
      style={{ left: x, top: y }}
      onMouseLeave={onClose}
    >
      {/* Copy: Serializes the node structure to the internal clipboard */}
      <button className="w-full text-left px-4 py-2 text-sm hover:bg-zinc-800 flex items-center gap-2 text-zinc-200 transition-colors" onClick={() => onAction('copy')}>
        <Copy size={14} /> Copy
      </button>
      
      {/* Cut: Copies the node and removes it from the tree */}
      <button className="w-full text-left px-4 py-2 text-sm hover:bg-zinc-800 flex items-center gap-2 text-zinc-200 transition-colors" onClick={() => onAction('cut')}>
        <Scissors size={14} /> Cut
      </button>
      
      {/* Paste (Replace): Overwrites the current node with the clipboard content */}
      <button 
        disabled={!clipboard}
        className="w-full text-left px-4 py-2 text-sm hover:bg-zinc-800 flex items-center gap-2 disabled:opacity-30 text-zinc-200 transition-colors" 
        onClick={() => onAction('paste-replace')}
      >
        <ClipboardPaste size={14} /> Paste (Replace)
      </button>
      
      {/* Paste (As Child): Adds the clipboard content as a child of the current node */}
      <button 
        disabled={!clipboard || node.type === 'constant'}
        className="w-full text-left px-4 py-2 text-sm hover:bg-zinc-800 flex items-center gap-2 disabled:opacity-30 text-zinc-200 transition-colors" 
        onClick={() => onAction('paste-child')}
      >
        <ChevronRight size={14} /> Paste (As Child)
      </button>
      
      <div className="h-px bg-zinc-800 my-1" />
      
      {/* Add Constant: Adds a new '0' constant node as a child */}
      <button className="w-full text-left px-4 py-2 text-sm hover:bg-zinc-800 flex items-center gap-2 text-zinc-200 transition-colors" onClick={() => onAction('add_constant')}>
        <Plus size={14} /> Add Constant
      </button>
      
      {/* Invert: Wraps the current node in a unary negation (-) function */}
      <button className="w-full text-left px-4 py-2 text-sm hover:bg-zinc-800 flex items-center gap-2 text-zinc-200 transition-colors" onClick={() => onAction('invert')}>
        <RotateCcw size={14} /> Invert
      </button>
      
      {/* Scale: Wraps the current node in a multiplication (*) with a constant '2' */}
      <button className="w-full text-left px-4 py-2 text-sm hover:bg-zinc-800 flex items-center gap-2 text-zinc-200 transition-colors" onClick={() => onAction('scale')}>
        <Maximize2 size={14} /> Scale
      </button>
    </div>
  );
};
