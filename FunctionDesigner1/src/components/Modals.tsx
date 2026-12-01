import React from 'react';
import { motion } from 'motion/react';
import { X } from 'lucide-react';
import { Node, UserFunction } from '../types';
import { findParams, PICKER_COLORS } from '../utils/nodeUtils';
import { createNode, duplicateNode, updateNodeRecursive } from '../engine/math';
import ReactMarkdown from 'react-markdown';
import { REQUIREMENTS_MD } from '../constants/requirements';

interface SaveFunctionModalProps {
  isOpen: boolean;
  onClose: () => void;
  selectedNode: Node | null;
  userFunctions: UserFunction[];
  setUserFunctions: (funcs: UserFunction[]) => void;
  selectedFuncColor: string;
  setSelectedFuncColor: (color: string) => void;
  functionTrees: Node[];
  setFunctionTrees: (trees: Node[]) => void;
  setSelectedNodeId: (id: string) => void;
}

/**
 * Modal for saving a sub-tree as a reusable user function.
 */
export const SaveFunctionModal: React.FC<SaveFunctionModalProps> = ({
  isOpen, onClose,
  selectedNode, userFunctions, setUserFunctions, 
  selectedFuncColor, setSelectedFuncColor,
  functionTrees, setFunctionTrees, setSelectedNodeId
}) => {
  if (!isOpen || !selectedNode) return null;

  const handleSave = () => {
    const nameInput = document.getElementById('save-func-name') as HTMLInputElement;
    const tagInput = document.getElementById('save-func-tag') as HTMLInputElement;
    const name = nameInput.value;
    const tag = tagInput.value;

    if (name && selectedNode) {
      const paramInfos = findParams(selectedNode);
      const params = paramInfos.map(p => p.name);
      const paramTags = paramInfos.map(p => p.tag || '');
      const defaultParams = paramInfos.map(p => p.defaultValue);

      // Strip children from parameters so they become "slots" in the new function
      const stripParams = (n: Node, parent?: Node): Node => {
        const isIfChild = parent?.type === 'ternary_op' && parent?.name === 'if';
        if (n.type === 'param' && !isIfChild) return { ...n, children: [] };
        return { ...n, children: n.children.map(c => stripParams(c, n)) };
      };

      const rootToSave = stripParams(duplicateNode(selectedNode));
      const newFunc: UserFunction = { 
        id: Math.random().toString(), 
        name, 
        tag,
        color: selectedFuncColor,
        root: rootToSave, 
        params,
        paramTags,
        defaultParams
      };

      setUserFunctions([...userFunctions, newFunc]);
      
      // Replace the original node in the tree with an instance of the new function
      const newNode = createNode(name, 'user_func', undefined, newFunc);
      newNode.isCollapsed = true;

      const findRoot = (id: string): Node | null => {
        for (const tree of functionTrees) {
          const find = (n: Node): boolean => {
            if (n.id === id) return true;
            return n.children.some(find);
          };
          if (find(tree)) return tree;
        }
        return null;
      };

      const root = findRoot(selectedNode.id);
      if (root) {
        const updated = functionTrees.map(tree => {
          if (tree.id === root.id) return newNode;
          return tree;
        });
        setFunctionTrees(updated.map(updateNodeRecursive));
        setSelectedNodeId(newNode.id);
      }
    }
    onClose();
  };

  return (
    <div className="fixed inset-0 bg-black/60 backdrop-blur-sm z-50 flex items-center justify-center p-4">
      <motion.div 
        initial={{ scale: 0.9, opacity: 0 }}
        animate={{ scale: 1, opacity: 1 }}
        exit={{ scale: 0.9, opacity: 0 }}
        className="bg-zinc-900 border border-zinc-800 p-6 rounded-xl w-96 shadow-2xl"
      >
        <div className="flex justify-between items-center mb-4">
          <h3 className="text-lg font-bold">Save User Function</h3>
          <button onClick={onClose}><X size={20} /></button>
        </div>
        <div className="space-y-4">
          <div>
            <label className="text-xs text-zinc-500 block mb-1">Function Name</label>
            <input id="save-func-name" className="w-full bg-zinc-800 border border-zinc-700 rounded px-3 py-2 outline-none focus:border-green-500" placeholder="e.g., MyOscillator" />
          </div>
          <div>
            <label className="text-xs text-zinc-500 block mb-1">Description/Tag</label>
            <input id="save-func-tag" className="w-full bg-zinc-800 border border-zinc-700 rounded px-3 py-2 outline-none focus:border-green-500" placeholder="e.g., A simple sine wave" />
          </div>
          <div>
            <label className="text-xs text-zinc-500 block mb-1">Theme Color</label>
            <div className="flex flex-wrap gap-2">
              {Object.keys(PICKER_COLORS).map(c => (
                <button 
                  key={c}
                  onClick={() => setSelectedFuncColor(c)}
                  className={`w-6 h-6 rounded-full border-2 transition-all ${selectedFuncColor === c ? 'border-white scale-110' : 'border-transparent opacity-50 hover:opacity-100'} ${PICKER_COLORS[c]}`}
                  title={c}
                />
              ))}
            </div>
          </div>
          <button 
            className="w-full bg-green-600 hover:bg-green-500 py-2 rounded font-bold transition-colors"
            onClick={handleSave}
          >
            Save Function
          </button>
        </div>
      </motion.div>
    </div>
  );
};

interface NamingTagModalProps {
  isOpen: boolean;
  onClose: () => void;
  onUpdateTag: (id: string, tag: string) => void;
  nodeId: string;
}

/**
 * Modal for setting a custom tag/label on a node.
 */
export const NamingTagModal: React.FC<NamingTagModalProps> = ({ isOpen, onClose, onUpdateTag, nodeId }) => {
  if (!isOpen) return null;

  const handleSetTag = () => {
    const tagInput = document.getElementById('tag-name-input') as HTMLInputElement;
    onUpdateTag(nodeId, tagInput.value);
    onClose();
  };

  return (
    <div className="fixed inset-0 bg-black/60 backdrop-blur-sm z-50 flex items-center justify-center p-4">
      <motion.div 
        initial={{ scale: 0.9, opacity: 0 }}
        animate={{ scale: 1, opacity: 1 }}
        exit={{ scale: 0.9, opacity: 0 }}
        className="bg-zinc-900 border border-zinc-800 p-6 rounded-xl w-96 shadow-2xl"
      >
        <div className="flex justify-between items-center mb-4">
          <h3 className="text-lg font-bold">Node Tag</h3>
          <button onClick={onClose}><X size={20} /></button>
        </div>
        <div className="space-y-4">
          <div>
            <label className="text-xs text-zinc-500 block mb-1">Tag Label</label>
            <input 
              id="tag-name-input" 
              autoFocus
              className="w-full bg-zinc-800 border border-zinc-700 rounded px-3 py-2 outline-none focus:border-green-500" 
              placeholder="e.g., Amplitude Control" 
              onKeyDown={(e) => {
                if (e.key === 'Enter') handleSetTag();
              }}
            />
          </div>
          <button 
            className="w-full bg-green-600 hover:bg-green-500 py-2 rounded font-bold transition-colors"
            onClick={handleSetTag}
          >
            Set Tag
          </button>
        </div>
      </motion.div>
    </div>
  );
};

interface NamingParamModalProps {
  isOpen: boolean;
  onClose: () => void;
  onAddParam: (targetId: string, name: string, replace: boolean) => void;
  targetId: string | null;
  replace: boolean;
}

/**
 * Modal for naming a new parameter node.
 */
export const NamingParamModal: React.FC<NamingParamModalProps> = ({ isOpen, onClose, onAddParam, targetId, replace }) => {
  if (!isOpen || !targetId) return null;

  const handleAddParam = () => {
    const nameInput = document.getElementById('param-name-input') as HTMLInputElement;
    const name = nameInput.value;
    if (name) {
      onAddParam(targetId, name, replace);
      onClose();
    }
  };

  return (
    <div className="fixed inset-0 bg-black/80 flex items-center justify-center z-50">
      <motion.div 
        initial={{ scale: 0.9, opacity: 0 }}
        animate={{ scale: 1, opacity: 1 }}
        exit={{ scale: 0.9, opacity: 0 }}
        className="bg-zinc-900 border border-zinc-800 p-6 rounded-xl w-96 shadow-2xl"
      >
        <div className="flex justify-between items-center mb-4">
          <h3 className="text-lg font-bold">Name Parameter</h3>
          <button onClick={onClose}><X size={20} /></button>
        </div>
        <div className="space-y-4">
          <div>
            <label className="text-xs text-zinc-500 block mb-1">Parameter Name</label>
            <input 
              id="param-name-input" 
              autoFocus
              className="w-full bg-zinc-800 border border-zinc-700 rounded px-3 py-2 outline-none focus:border-green-500" 
              placeholder="e.g., cutoff" 
              onKeyDown={(e) => {
                if (e.key === 'Enter') handleAddParam();
              }}
            />
          </div>
          <button 
            className="w-full bg-green-600 hover:bg-green-500 py-2 rounded font-bold transition-colors"
            onClick={handleAddParam}
          >
            Add Parameter
          </button>
        </div>
      </motion.div>
    </div>
  );
};

interface RequirementsModalProps {
  isOpen: boolean;
  onClose: () => void;
}

/**
 * Modal for viewing the application requirements.
 */
export const RequirementsModal: React.FC<RequirementsModalProps> = ({ isOpen, onClose }) => {
  if (!isOpen) return null;

  return (
    <div className="fixed inset-0 bg-black/80 backdrop-blur-md z-50 flex items-center justify-center p-4 md:p-10">
      <motion.div 
        initial={{ scale: 0.9, opacity: 0, y: 20 }}
        animate={{ scale: 1, opacity: 1, y: 0 }}
        exit={{ scale: 0.9, opacity: 0, y: 20 }}
        className="bg-zinc-900 border border-zinc-800 rounded-2xl w-full max-w-4xl max-h-full shadow-2xl flex flex-col overflow-hidden"
      >
        <div className="flex justify-between items-center p-6 border-b border-zinc-800 bg-zinc-900/50">
          <div className="flex items-center gap-3">
            <div className="w-2 h-8 bg-green-500 rounded-full" />
            <h3 className="text-xl font-bold tracking-tight">System Requirements & Documentation</h3>
          </div>
          <button 
            onClick={onClose}
            className="p-2 hover:bg-zinc-800 rounded-full transition-colors text-zinc-400 hover:text-white"
          >
            <X size={24} />
          </button>
        </div>
        
        <div className="flex-1 overflow-y-auto p-8 prose prose-invert prose-zinc max-w-none">
          <div className="markdown-body">
            <ReactMarkdown>{REQUIREMENTS_MD}</ReactMarkdown>
          </div>
        </div>
        
        <div className="p-4 border-t border-zinc-800 bg-zinc-950/50 flex justify-end">
          <button 
            onClick={onClose}
            className="px-6 py-2 bg-zinc-800 hover:bg-zinc-700 rounded-lg font-bold transition-colors"
          >
            Close
          </button>
        </div>
      </motion.div>
    </div>
  );
};
