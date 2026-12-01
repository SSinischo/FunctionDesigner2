import React, { useState, useEffect, useRef, useMemo, useCallback } from 'react';
import { 
  Plus, 
  Minus, 
  Play, 
  Pause, 
  Trash2, 
  ChevronRight, 
  ChevronDown, 
  Edit2, 
  Save,
  Settings,
  FunctionSquare,
  Variable,
  Hash,
  Activity,
  Copy,
  PlusCircle,
  X,
  Keyboard,
  Tag,
  Scissors,
  ClipboardPaste,
  RotateCcw,
  Maximize2,
  Menu,
  ChevronLeft,
  XCircle,
  FileDown,
  FileUp,
  Undo2,
  Redo2,
  MousePointer2,
  Grab,
  Replace,
  ArrowDownToLine,
  ArrowUpToLine,
  ArrowLeftRight,
  Hammer,
  Zap,
  Sliders,
  Square,
  Filter,
  BookOpen
} from 'lucide-react';
import { motion, AnimatePresence } from 'motion/react';
import { 
  Node, 
  NodeType, 
  RESOLUTION_X, 
  RESOLUTION_Y, 
  UserFunction,
  INITIAL_FREQ,
  ParameterSlider 
} from './types';
import { 
  validateNode, 
  compileFormula, 
  evaluateNode, 
  createNode, 
  updateNodeRecursive,
  duplicateNode,
  parseFormula,
  createPeriodicWaveFromData,
  PERIODIC_FUNCS,
  UNARY_FUNCS,
  SPECIAL_FUNCS,
  BINARY_OPS
} from './engine/math';
import { BUILTIN_FUNCTIONS } from './engine/builtins';

// Import refactored components and utilities
import { 
  findParams, 
  isSavableNode, 
  getNodeColor, 
  PICKER_COLORS 
} from './utils/nodeUtils';
import { ContextMenu } from './components/ContextMenu';
import { FormulaInput } from './components/FormulaInput';
import { PreviewPanel } from './components/PreviewPanel';
import { NodePalette } from './components/NodePalette';
import { TreeView } from './components/TreeView';
import { ParameterSliders } from './components/ParameterSliders';
import { 
  SaveFunctionModal, 
  NamingTagModal, 
  NamingParamModal,
  RequirementsModal
} from './components/Modals';

/**
 * Main Application Component: Function Tree Visualizer
 * 
 * This application allows users to build complex mathematical functions using a visual tree structure.
 * It's designed for audio synthesis and visualization, where functions are evaluated over time (w, x)
 * and across frames (y, z).
 * 
 * For a Python developer:
 * - Think of the 'functionTrees' state as a list of Abstract Syntax Trees (ASTs).
 * - Each 'Node' is a dictionary-like object representing an operation or value.
 * - 'evaluateNode' is the recursive execution engine.
 * - 'useState' is like a class property that triggers a UI refresh when changed.
 * - 'useEffect' is like a post-init hook or a watcher that runs when specific variables change.
 */
export default function App() {
  const paletteCategories = useMemo(() => [
    { name: 'Constants', icon: <Hash size={18} /> },
    { name: 'Operators', icon: <Plus size={18} /> },
    { name: 'Periodic', icon: <Activity size={18} /> },
    { name: 'Unary', icon: <Minus size={18} /> },
    { name: 'Special', icon: <Settings size={18} /> },
    { name: 'Parameters', icon: <Tag size={18} /> },
    { name: 'Built-in', icon: <Hammer size={18} /> },
    { name: 'Filters', icon: <Filter size={18} /> },
    { name: 'User', icon: <FunctionSquare size={18} /> },
    { name: 'Sliders', icon: <Sliders size={18} /> },
  ], []);

  // --- STATE MANAGEMENT ---
  // In React, state is immutable. To change it, you call the 'set' function with a NEW copy.
  // This is like replacing an entire object in Python rather than modifying its attributes.

  // The main data structure: a list of root nodes for our function trees.
  const [functionTrees, setFunctionTrees] = useState<Node[]>([]);
  
  // The ID of the currently selected node in the visual tree.
  const [selectedNodeId, setSelectedNodeId] = useState<string | null>(null);
  
  // Playback state: which frame are we currently looking at?
  const [currentFrame, setCurrentFrame] = useState(0);
  const [isPlaying, setIsPlaying] = useState(false);
  
  // User-defined reusable functions (sub-trees).
  const [userFunctions, setUserFunctions] = useState<UserFunction[]>([]);
  
  // Drag and drop state: what is currently being moved?
  const [draggedNode, setDraggedNode] = useState<{ name: string; type: NodeType; userFunc?: UserFunction; sourceNode?: Node } | null>(null);
  
  // Modal visibility states.
  const [isSavingFunc, setIsSavingFunc] = useState(false);
  const [hoveredParamName, setHoveredParamName] = useState<string | null>(null);
  const [selectedFuncColor, setSelectedFuncColor] = useState('amber');
  const [isNamingParam, setIsNamingParam] = useState<{ targetId: string | null; replace: boolean } | null>(null);
  const [isNamingTag, setIsNamingTag] = useState<{ nodeId: string } | null>(null);
  const [isShowingRequirements, setIsShowingRequirements] = useState(false);
  
  const [parameterSliders, setParameterSliders] = useState<Record<string, ParameterSlider>>({});
  
  // Inline editing state: which node is being renamed/edited?
  const [editingNodeId, setEditingNodeId] = useState<string | null>(null);
  
  // Copy/Paste buffer.
  const [clipboard, setClipboard] = useState<Node | null>(null);
  
  // Context menu position and target.
  const [contextMenu, setContextMenu] = useState<{ x: number; y: number; nodeId: string } | null>(null);
  
  // Audio preview frequency (Hz).
  const [previewFrequency, setPreviewFrequency] = useState(100);
  
  // The raw string value in the formula input box.
  const [formulaValue, setFormulaValue] = useState('');
  
  // UI layout states.
  const [isPaletteOpen, setIsPaletteOpen] = useState(false);
  const [selectedCategoryIndex, setSelectedCategoryIndex] = useState(0);
  
  // Flag to ensure we don't overwrite local storage with empty state on first load.
  const [isLoaded, setIsLoaded] = useState(false);
  
  // Refs are like instance variables that DON'T trigger a re-render when changed.
  // They are useful for DOM elements or values used in timers/audio.
  const formulaInputRef = useRef<HTMLInputElement>(null);

  // Focus the formula input whenever a node is selected.
  // This is like an 'on_selection_changed' event handler.
  useEffect(() => {
    if (selectedNodeId && formulaInputRef.current) {
      formulaInputRef.current.focus();
    }
  }, [selectedNodeId]);

  // --- PERSISTENCE (Local Storage) ---
  // Load saved project from the browser's local storage on startup.
  useEffect(() => {
    const savedTrees = localStorage.getItem('functionTrees');
    const savedFuncs = localStorage.getItem('userFunctions');
    if (savedTrees) {
      try {
        const parsed = JSON.parse(savedTrees);
        if (Array.isArray(parsed)) setFunctionTrees(parsed);
      } catch (e) { console.error('Failed to load trees', e); }
    }
    if (savedFuncs) {
      try {
        const parsed = JSON.parse(savedFuncs);
        if (Array.isArray(parsed)) setUserFunctions(parsed);
      } catch (e) { console.error('Failed to load funcs', e); }
    }
    setIsLoaded(true);
  }, []);

  // Save to local storage whenever the data changes.
  useEffect(() => {
    if (isLoaded) {
      localStorage.setItem('functionTrees', JSON.stringify(functionTrees));
      localStorage.setItem('userFunctions', JSON.stringify(userFunctions));
    }
  }, [functionTrees, userFunctions, isLoaded]);

  const exportProject = () => {
    const data = { functionTrees, userFunctions };
    const blob = new Blob([JSON.stringify(data, null, 2)], { type: 'application/json' });
    const url = URL.createObjectURL(blob);
    const a = document.createElement('a');
    a.href = url;
    a.download = 'formula-project.json';
    a.click();
    URL.revokeObjectURL(url);
  };

  const importProject = (e: React.ChangeEvent<HTMLInputElement>) => {
    const file = e.target.files?.[0];
    if (!file) return;
    const reader = new FileReader();
    reader.onload = (event) => {
      try {
        const data = JSON.parse(event.target?.result as string);
        if (data.functionTrees && data.userFunctions) {
          setFunctionTrees(data.functionTrees);
          setUserFunctions(data.userFunctions);
          if (data.functionTrees.length > 0) {
            setSelectedNodeId(data.functionTrees[0].id);
          }
        }
      } catch (err) {
        console.error('Failed to import project', err);
        alert('Failed to import project: Invalid file format');
      }
    };
    reader.readAsText(file);
    e.target.value = '';
  };

  /**
   * Handler for when a node is dropped onto the palette.
   * This is used for saving user functions.
   * 
   * For Python developers: This is like an event callback triggered by a drag-and-drop action.
   */
  const handlePaletteDrop = () => {
    // We only trigger the save modal if the dragged node is from the tree (has a sourceNode)
    // and is a complex enough structure to be worth saving (isSavableNode).
    if (draggedNode?.sourceNode && isSavableNode(draggedNode.sourceNode)) {
      setSelectedNodeId(draggedNode.sourceNode.id);
      setIsSavingFunc(true);
    }
  };

  /**
   * Handler for when a node is selected from the palette (clicked).
   * 
   * For Python developers: This sets the "holding" state, allowing the user to 
   * "stamp" the node into the tree later.
   */
  const handlePaletteSelect = (node: any) => {
    setHeldPaletteNode(node);
    // Close the mobile palette if it's open
    if (isPaletteOpen) setIsPaletteOpen(false);
  };
  const [heldPaletteNode, setHeldPaletteNode] = useState<{ name: string; type: NodeType; userFunc?: UserFunction; sourceNode?: Node } | null>(null);

  const [history, setHistory] = useState<Node[][]>([]);
  const [historyIndex, setHistoryIndex] = useState(-1);
  const isUndoRedo = useRef(false);

  const audioCtxRef = useRef<AudioContext | null>(null);
  const oscRef = useRef<OscillatorNode | null>(null);
  const gainRef = useRef<GainNode | null>(null);
  const activeSourceRef = useRef<{ source: AudioScheduledSourceNode, gain: GainNode, startTime: number } | null>(null);
  const lastUpdateRef = useRef<number>(0);

  const handleContextMenuAction = (action: string) => {
    if (!contextMenu) return;
    const { nodeId } = contextMenu;
    setContextMenu(null);

    const findAndModify = (nodes: Node[], targetId: string, modifier: (n: Node) => Node | null): Node[] => {
      return nodes.map(n => {
        if (n.id === targetId) return modifier(n);
        return { ...n, children: findAndModify(n.children, targetId, modifier) as Node[] };
      }).filter(n => n !== null) as Node[];
    };

    const findNode = (nodes: Node[], targetId: string): Node | null => {
      for (const n of nodes) {
        if (n.id === targetId) return n;
        const found = findNode(n.children, targetId);
        if (found) return found;
      }
      return null;
    };

    const targetNode = findNode(functionTrees, nodeId);
    if (!targetNode) return;

    let newTrees = [...functionTrees];

    let targetParamName: string | null = null;
    let newParamChildren: Node[] = [];

    const isInsideParam = (nodes: Node[], targetId: string, currentInside: boolean = false): boolean => {
      for (const n of nodes) {
        const inside = currentInside || n.type === 'param';
        if (n.id === targetId) return inside;
        if (isInsideParam(n.children, targetId, inside)) return true;
      }
      return false;
    };

    switch (action) {
      case 'add_constant':
        const constantNode = createNode('0', 'constant');
        newTrees = findAndModify(newTrees, nodeId, (node) => {
          if (node.type === 'param') {
            targetParamName = node.name;
            newParamChildren = [...node.children, constantNode];
          }
          return {
            ...node,
            children: [...node.children, constantNode],
            isCollapsed: false
          };
        });
        setSelectedNodeId(constantNode.id);
        setEditingNodeId(constantNode.id);
        break;
      case 'copy':
        setClipboard(duplicateNode(targetNode));
        break;
      case 'cut':
        setClipboard(duplicateNode(targetNode));
        newTrees = findAndModify(newTrees, nodeId, () => null);
        break;
      case 'paste-replace':
        if (clipboard) {
          // Constraint: cannot add a parameter as any descendant of a parameter
          if (clipboard.type === 'param' && isInsideParam(functionTrees, nodeId)) {
            break;
          }
          newTrees = findAndModify(newTrees, nodeId, () => duplicateNode(clipboard));
        }
        break;
      case 'paste-child':
        if (clipboard) {
          // Constraint: cannot add a parameter as any descendant of a parameter
          if (clipboard.type === 'param' && (isInsideParam(functionTrees, nodeId) || targetNode.type === 'param')) {
            break;
          }
          newTrees = findAndModify(newTrees, nodeId, (n) => {
            const newNode = duplicateNode(clipboard);
            const updatedChildren = [...n.children, newNode];
            if (n.type === 'param') {
              targetParamName = n.name;
              newParamChildren = updatedChildren;
            }
            return {
              ...n,
              children: updatedChildren
            };
          });
        }
        break;
      case 'invert': {
        const negateNode = createNode('-', 'unary_func');
        negateNode.children = [duplicateNode(targetNode)];
        newTrees = findAndModify(newTrees, nodeId, () => negateNode);
        break;
      }
      case 'scale': {
        const mulNode = createNode('*', 'binary_op');
        const constNode = createNode('2', 'constant', 2);
        mulNode.children = [duplicateNode(targetNode), constNode];
        newTrees = findAndModify(newTrees, nodeId, () => mulNode);
        setEditingNodeId(constNode.id);
        break;
      }
    }

    let finalTrees = newTrees;
    if (targetParamName) {
      finalTrees = syncParamsByName(newTrees, targetParamName, newParamChildren);
    }

    setFunctionTrees(finalTrees.map(updateNodeRecursive));
  };

  // History management
  useEffect(() => {
    if (history.length === 0) {
      setHistory([[]]);
      setHistoryIndex(0);
    }
  }, []);

  useEffect(() => {
    if (isUndoRedo.current) {
      isUndoRedo.current = false;
      return;
    }
    if (history.length === 0) return;

    const currentStr = JSON.stringify(functionTrees);
    const lastStr = JSON.stringify(history[historyIndex]);
    
    if (currentStr === lastStr) return;

    setHistory(prev => {
      const next = prev.slice(0, historyIndex + 1);
      next.push(JSON.parse(currentStr));
      if (next.length > 50) next.shift();
      return next;
    });
    setHistoryIndex(prev => Math.min(prev + 1, 49));
  }, [functionTrees]);

  const undo = useCallback(() => {
    if (historyIndex > 0) {
      isUndoRedo.current = true;
      const prevState = history[historyIndex - 1];
      setFunctionTrees(JSON.parse(JSON.stringify(prevState)));
      setHistoryIndex(historyIndex - 1);
    }
  }, [history, historyIndex]);

  const redo = useCallback(() => {
    if (historyIndex < history.length - 1) {
      isUndoRedo.current = true;
      const nextState = history[historyIndex + 1];
      setFunctionTrees(JSON.parse(JSON.stringify(nextState)));
      setHistoryIndex(historyIndex + 1);
    }
  }, [history, historyIndex]);

  // Derived state
  const selectedNode = useMemo(() => {
    if (functionTrees.length === 0 || !selectedNodeId) return null;
    const findNode = (n: Node): Node | null => {
      if (n.id === selectedNodeId) return n;
      for (const child of n.children) {
        const found = findNode(child);
        if (found) return found;
      }
      return null;
    };
    for (const tree of functionTrees) {
      const found = findNode(tree);
      if (found) return found;
    }
    return null;
  }, [functionTrees, selectedNodeId]);

  const compiledData = useMemo(() => {
    if (selectedNode && selectedNode.isValid) {
      return evaluateNode(selectedNode);
    }
    return null;
  }, [selectedNode]);

  useEffect(() => {
    if (selectedNode) {
      if (selectedNode.type === 'param') {
        setFormulaValue(selectedNode.children[0]?.formula || '');
      } else {
        setFormulaValue(selectedNode.formula);
      }
    } else {
      setFormulaValue('');
    }
  }, [selectedNode]);

  const isParamWithNoValue = selectedNode?.type === 'param' && selectedNode.children.length === 0;

  // Audio logic
  useEffect(() => {
    if (isPlaying && compiledData && compiledData[currentFrame]) {
      const now = Date.now();
      const cycleDuration = 1000 / (previewFrequency || 1);
      const minInterval = Math.max(50, cycleDuration); // At least 50ms or one cycle

      if (now - lastUpdateRef.current < minInterval) {
        const timer = setTimeout(() => {
          // Trigger re-render to retry
          setCurrentFrame(f => f);
        }, minInterval - (now - lastUpdateRef.current));
        return () => clearTimeout(timer);
      }
      lastUpdateRef.current = now;

      if (!audioCtxRef.current) {
        audioCtxRef.current = new AudioContext();
        gainRef.current = audioCtxRef.current.createGain();
        gainRef.current.gain.value = 0.2;
        gainRef.current.connect(audioCtxRef.current.destination);
      }
      
      const ctx = audioCtxRef.current;
      const frameData = compiledData[currentFrame];
      
      const wave = createPeriodicWaveFromData(ctx, frameData);
      const source = ctx.createOscillator();
      source.setPeriodicWave(wave);
      source.frequency.value = previewFrequency;
      
      const fadeGain = ctx.createGain();
      const fadeTime = 0.05; // 50ms crossfade for smoother blending
      fadeGain.gain.setValueAtTime(0, ctx.currentTime);
      fadeGain.gain.linearRampToValueAtTime(1, ctx.currentTime + fadeTime);
      
      source.connect(fadeGain);
      fadeGain.connect(gainRef.current!);
      source.start();

      const prevSource = activeSourceRef.current;
      activeSourceRef.current = { source, gain: fadeGain, startTime: ctx.currentTime };

      if (prevSource) {
        const stopTime = ctx.currentTime + fadeTime;
        prevSource.gain.gain.linearRampToValueAtTime(0, stopTime);
        (prevSource.source as OscillatorNode).stop(stopTime);
      }
    } else {
      if (activeSourceRef.current) {
        const ctx = audioCtxRef.current;
        if (ctx) {
          const fadeTime = 0.05;
          const stopTime = ctx.currentTime + fadeTime;
          activeSourceRef.current.gain.gain.linearRampToValueAtTime(0, stopTime);
          (activeSourceRef.current.source as OscillatorNode).stop(stopTime);
          activeSourceRef.current = null;
        }
      }
    }
  }, [isPlaying, compiledData, currentFrame, previewFrequency]);

  // Tree manipulation
  const syncParamsByName = useCallback((nodes: Node[], name: string, children: Node[], tag?: string, value?: number, parent?: Node): Node[] => {
    return nodes.map(n => {
      const isInternalIfSlot = n.type === 'param' && 
        ['Condition', 'Then', 'Else'].includes(n.name) && 
        parent?.type === 'ternary_op' && parent?.name === 'if';

      if (n.type === 'param' && n.name === name && !isInternalIfSlot) {
        return { 
          ...n, 
          children: children.map(duplicateNode),
          tag: tag !== undefined ? tag : n.tag,
          value: value !== undefined ? value : n.value
        };
      }
      return { ...n, children: syncParamsByName(n.children, name, children, tag, value, n) };
    });
  }, []);

  const syncTrees = useCallback((trees: Node[], modifiedNodeId: string, originalTrees: Node[]): Node[] => {
    // 1. Find the param node in originalTrees that contains modifiedNodeId as a descendant OR is modifiedNodeId itself
    const findParamAncestor = (nodes: Node[], parent?: Node): Node | null => {
      for (const n of nodes) {
        const isDescendantOrSelf = (node: Node): boolean => {
          if (node.id === modifiedNodeId) return true;
          return node.children.some(isDescendantOrSelf);
        };
        
        const isInternalIfSlot = n.type === 'param' && 
          ['Condition', 'Then', 'Else'].includes(n.name) && 
          parent?.type === 'ternary_op' && parent?.name === 'if';

        if (n.type === 'param' && isDescendantOrSelf(n) && !isInternalIfSlot) {
          return n;
        }
        const found = findParamAncestor(n.children, n);
        if (found) return found;
      }
      return null;
    };

    const paramAncestor = findParamAncestor(originalTrees);
    if (!paramAncestor) return trees;

    // 2. Find the updated version of this paramAncestor in the new trees
    const findUpdatedNode = (nodes: Node[]): Node | null => {
      for (const n of nodes) {
        if (n.id === paramAncestor.id) return n;
        const found = findUpdatedNode(n.children);
        if (found) return found;
      }
      return null;
    };

    const updatedNode = findUpdatedNode(trees);
    
    if (!updatedNode || updatedNode.type !== 'param') {
      // Param was replaced by something else (or deleted), sync the replacement/empty state
      const replacement = updatedNode || { ...paramAncestor, children: [] };
      const syncReplacement = (nodes: Node[], parent?: Node): Node[] => {
        return nodes.map(n => {
          const isInternalIfSlot = n.type === 'param' && 
            ['Condition', 'Then', 'Else'].includes(n.name) && 
            parent?.type === 'ternary_op' && parent?.name === 'if';

          if (n.type === 'param' && n.name === paramAncestor.name && !isInternalIfSlot) {
            // If it was deleted (updatedNode is null), we just clear children of other params
            if (!updatedNode) return { ...n, children: [] };
            return { ...duplicateNode(replacement), id: n.id, parentId: n.parentId };
          }
          return { ...n, children: syncReplacement(n.children, n) };
        });
      };
      return syncReplacement(trees);
    } else {
      // Children, tag, or value changed, sync them
      return syncParamsByName(trees, updatedNode.name, updatedNode.children, updatedNode.tag, updatedNode.value);
    }
  }, [syncParamsByName]);

  const addNodeToTree = useCallback((targetId: string | null, newNode: Node, replace: boolean = false, insertParent: boolean = false, rearrange: boolean = false) => {
    if (draggedNode?.sourceNode?.id === targetId && !rearrange) return;
    let currentTrees = [...functionTrees];

    // Helper to check if a node is an ancestor of another
    const isAncestor = (ancestor: Node, targetId: string): boolean => {
      if (ancestor.id === targetId) return true;
      return ancestor.children.some(c => isAncestor(c, targetId));
    };

    // If we're moving a node (and not rearranging)
    if (draggedNode?.sourceNode && !rearrange) {
      const sourceId = draggedNode.sourceNode.id;
      
      // Check for parent-into-child drag
      let promotedChild: Node | null = null;
      if (targetId && isAncestor(draggedNode.sourceNode, targetId)) {
        // Find the child of sourceNode that is an ancestor of targetId
        promotedChild = draggedNode.sourceNode.children.find(c => isAncestor(c, targetId!)) || null;
      }

      const removeNode = (n: Node): Node | null => {
        if (n.id === sourceId) {
          return promotedChild; // Replace with promoted child if applicable, else null
        }
        return {
          ...n,
          children: n.children
            .filter(c => c.id !== (promotedChild?.id === sourceId ? '' : promotedChild?.id)) 
            .map(removeNode)
            .filter((c): c is Node => c !== null)
        };
      };

      currentTrees = currentTrees
        .map(tree => {
          if (tree.id === sourceId) return promotedChild;
          return removeNode(tree);
        })
        .filter((t): t is Node => t !== null);
    }

    if (newNode.type === 'user_func') {
      newNode = updateNodeRecursive(newNode);
    }

    if (!targetId) {
      setFunctionTrees([...currentTrees, newNode]);
      setSelectedNodeId(newNode.id);
      return;
    }

    const updateTree = (n: Node, isInsideParam: boolean = false): Node => {
      const currentlyInsideParam = isInsideParam || n.type === 'param';

      if (rearrange) {
        // Handle rearrangement at parent level
        if (n.children.some(c => c.id === targetId)) {
          const targetIdx = n.children.findIndex(c => c.id === targetId);
          const sourceIdx = n.children.findIndex(c => c.id === newNode.id);
          
          if (sourceIdx !== -1) {
            const newChildren = [...n.children];
            const [moved] = newChildren.splice(sourceIdx, 1);
            newChildren.splice(targetIdx, 0, moved);
            return { ...n, children: newChildren };
          }
        }
      }

      if (n.id === targetId) {
        // Constraint: cannot add a parameter as any descendant of a parameter
        if (newNode.type === 'param' && currentlyInsideParam) {
          return n;
        }

        if (insertParent) {
          const newNodeWithChild = { 
            ...newNode, 
            parentId: n.parentId,
            children: [ { ...n, parentId: newNode.id } ] 
          };
          return newNodeWithChild;
        }
        if (replace) {
          // If the target is a parameter (e.g. in a user function or a global param), 
          // "replacing" it should actually replace its value (child).
          if (n.type === 'param') {
            return { ...n, children: [{ ...newNode, parentId: n.id }] };
          }

          let finalChildren = newNode.children;
          
          if (n.children.length > 0) {
            if (newNode.type === 'user_func') {
              finalChildren = newNode.children.map((pNode, i) => {
                if (n.children[i]) {
                  const existingValue = n.children[i].type === 'param' 
                    ? (n.children[i].children.length > 0 ? n.children[i].children[0] : null)
                    : n.children[i];
                  
                  if (existingValue) {
                    return { ...pNode, children: [existingValue], parentId: n.id };
                  }
                }
                return pNode;
              });
            } else {
              if (newNode.children.length === 0) {
                finalChildren = n.children.map(c => ({ ...c, parentId: n.id }));
              }
            }
          }
          
          return { ...newNode, id: n.id, parentId: n.parentId, children: finalChildren };
        }
        if (n.type === 'param') {
          if (n.children.length > 0) {
            const existingChild = n.children[0];
            const updatedChild = {
              ...existingChild,
              children: [...existingChild.children, { ...newNode, parentId: existingChild.id }]
            };
            return { ...n, children: [updatedChild] };
          }
          return { ...n, children: [{ ...newNode, parentId: n.id }] };
        }
        return { ...n, children: [...n.children, { ...newNode, parentId: n.id }] };
      }
      return { ...n, children: n.children.map(c => updateTree(c, currentlyInsideParam)) };
    };

    if (rearrange) {
      if (currentTrees.some(t => t.id === targetId)) {
        const targetIdx = currentTrees.findIndex(t => t.id === targetId);
        const sourceIdx = currentTrees.findIndex(t => t.id === newNode.id);
        if (sourceIdx !== -1) {
          const newTrees = [...currentTrees];
          const [moved] = newTrees.splice(sourceIdx, 1);
          newTrees.splice(targetIdx, 0, moved);
          setFunctionTrees(newTrees.map(updateNodeRecursive));
          return;
        }
      }
    }

    const updated = currentTrees.map(tree => updateTree(tree));
    const finalTrees = syncTrees(updated, newNode.id, currentTrees);

    setFunctionTrees(finalTrees.map(updateNodeRecursive));
  }, [functionTrees, draggedNode, syncTrees, updateNodeRecursive]);

  const handleUpdateSlider = useCallback((name: string, updates: Partial<ParameterSlider>) => {
    setParameterSliders(prev => {
      const current = prev[name] || { name, min: 0, max: 1, value: 0.5, isActive: false };
      const updated = { ...current, ...updates };
      
      if (updated.isActive) {
        setFunctionTrees(trees => {
          const sync = (nodes: Node[]): Node[] => {
            return nodes.map(n => {
              if (n.type === 'param' && n.name === name) {
                let child = n.children[0];
                if (!child || child.type !== 'constant') {
                  child = createNode(updated.value.toFixed(4), 'constant', updated.value);
                } else {
                  child = { ...child, name: updated.value.toFixed(4), value: updated.value, formula: updated.value.toString() };
                }
                return { ...n, children: [child] };
              }
              return { ...n, children: sync(n.children) };
            });
          };
          
          const syncedTrees = sync(trees);
          
          // Recompute formulas and validate
          return syncedTrees.map(updateNodeRecursive);
        });
      }
      
      return { ...prev, [name]: updated };
    });
  }, [updateNodeRecursive]);

  const handleToggleSlider = useCallback((name: string) => {
    setParameterSliders(prev => {
      const current = prev[name] || { name, min: 0, max: 1, value: 0.5, isActive: false };
      const nextActive = !current.isActive;
      
      if (nextActive) {
        setFunctionTrees(trees => {
          const sync = (nodes: Node[]): Node[] => {
            return nodes.map(n => {
              if (n.type === 'param' && n.name === name) {
                const child = createNode(current.value.toFixed(4), 'constant', current.value);
                return { ...n, children: [child] };
              }
              return { ...n, children: sync(n.children) };
            });
          };
          return sync(trees).map(updateNodeRecursive);
        });
      } else {
        // Remove children when slider is disabled
        setFunctionTrees(trees => {
          const sync = (nodes: Node[]): Node[] => {
            return nodes.map(n => {
              if (n.type === 'param' && n.name === name) {
                return { ...n, children: [] };
              }
              return { ...n, children: sync(n.children) };
            });
          };
          return sync(trees).map(updateNodeRecursive);
        });
      }
      
      return { ...prev, [name]: { ...current, isActive: nextActive } };
    });
  }, [updateNodeRecursive]);

  const handleAddSlider = useCallback((name: string) => {
    setSelectedCategoryIndex(paletteCategories.findIndex(c => c.name === 'Sliders'));
    setParameterSliders(prev => {
      if (prev[name]) return prev;
      return {
        ...prev,
        [name]: { name, min: 0, max: 1, value: 0.5, isActive: false }
      };
    });
  }, [paletteCategories]);

  const deleteNode = useCallback((id: string) => {
    // Check if this node is a child of a parameter controlled by a slider
    const findParent = (nodes: Node[], targetId: string): Node | null => {
      for (const n of nodes) {
        if (n.children.some(c => c.id === targetId)) return n;
        const found = findParent(n.children, targetId);
        if (found) return found;
      }
      return null;
    };

    const parent = findParent(functionTrees, id);
    if (parent && parent.type === 'param' && parameterSliders[parent.name]?.isActive) {
      return; // Cannot delete child of active slider
    }

    const updated = functionTrees
      .map(tree => {
        if (tree.id === id) {
          if (tree.isLocked) return tree;
          return null;
        }
        const removeNode = (n: Node): Node | null => {
          if (n.id === id) {
            if (n.isLocked) {
              // If it's a locked parameter, we don't remove it, we just clear its children (value)
              if (n.type === 'param') return { ...n, children: [] };
              return n;
            }
            return null;
          }
          return { ...n, children: n.children.map(removeNode).filter((c): c is Node => c !== null) };
        };
        return removeNode(tree);
      })
      .filter((t): t is Node => t !== null);

    const finalTrees = syncTrees(updated, id, functionTrees);

    setFunctionTrees(finalTrees.map(updateNodeRecursive));
    if (selectedNodeId === id) {
      // Check if it still exists elsewhere
      const findNode = (n: Node): Node | null => {
        if (n.id === id) return n;
        for (const child of n.children) {
          const found = findNode(child);
          if (found) return found;
        }
        return null;
      };
      let stillExists = false;
      for (const tree of finalTrees) {
        if (findNode(tree)) {
          stillExists = true;
          break;
        }
      }
      if (!stillExists) setSelectedNodeId(null);
    }
  }, [functionTrees, selectedNodeId, syncParamsByName]);

  const updateConstant = useCallback((id: string, val: string) => {
    const num = parseFloat(val);
    const updateTree = (n: Node): Node => {
      if (n.id === id) {
        const parsed = parseFormula(val, userFunctions);
        if (parsed) {
          return { ...parsed, id: n.id, parentId: n.parentId };
        }
        return { ...n, name: val, value: isNaN(num) ? undefined : num };
      }
      return { ...n, children: n.children.map(updateTree) };
    };
    const updated = functionTrees.map(updateTree);
    const synced = syncTrees(updated, id, functionTrees);
    
    // Disable slider if this constant is a child of a param
    const findParamParent = (nodes: Node[]): Node | null => {
      for (const n of nodes) {
        if (n.children.some(c => c.id === id)) {
          if (n.type === 'param') return n;
        }
        const found = findParamParent(n.children);
        if (found) return found;
      }
      return null;
    };
    const paramParent = findParamParent(functionTrees);
    if (paramParent && parameterSliders[paramParent.name]?.isActive) {
      setParameterSliders(prev => ({
        ...prev,
        [paramParent.name]: { ...prev[paramParent.name], isActive: false }
      }));
    }

    setFunctionTrees(synced.map(updateNodeRecursive));
    setEditingNodeId(null);
  }, [functionTrees, userFunctions, syncTrees, updateNodeRecursive, parameterSliders]);

  const updateTag = useCallback((id: string, tag: string) => {
    const updateTree = (n: Node): Node => {
      if (n.id === id) return { ...n, tag };
      return { ...n, children: n.children.map(updateTree) };
    };
    const updated = functionTrees.map(updateTree);
    const synced = syncTrees(updated, id, functionTrees);
    setFunctionTrees(synced.map(updateNodeRecursive));
    setIsNamingTag(null);
  }, [functionTrees, syncTrees, updateNodeRecursive]);

  const toggleCollapse = useCallback((id: string, expandAll: boolean = false) => {
    const update = (n: Node): Node => {
      if (n.id === id) {
        const nextCollapsed = !n.isCollapsed;
        if (expandAll && !nextCollapsed) {
          const expandRecursive = (node: Node): Node => ({
            ...node,
            isCollapsed: false,
            children: node.children.map(expandRecursive)
          });
          return expandRecursive(n);
        }
        return { ...n, isCollapsed: nextCollapsed };
      }
      return { ...n, children: n.children.map(update) };
    };
    setFunctionTrees(functionTrees.map(update));
  }, [functionTrees]);

  const handleFormulaInput = useCallback((formula: string) => {
    // Build a map of "opaque" nodes that should be preserved if their formula matches
    const opaqueNodes = new Map<string, Node>();
    if (selectedNode) {
      const collectOpaque = (n: Node) => {
        // We use the formula without the zero-width spaces as the key
        const cleanFormula = n.formula.replace(/\u200B/g, '');
        if (cleanFormula && (n.type === 'user_func' || n.type === 'param')) {
          opaqueNodes.set(cleanFormula, n);
        }
        n.children.forEach(collectOpaque);
      };
      collectOpaque(selectedNode);
    }

    const newNode = parseFormula(formula, userFunctions, opaqueNodes);
    if (newNode) {
      if (selectedNodeId && functionTrees.length > 0) {
        const updateTree = (n: Node): Node => {
          if (n.id === selectedNodeId) {
            if (n.type === 'param') {
              // If a parameter is selected, the formula becomes its child
              return { 
                ...n, 
                children: [{ ...newNode, parentId: n.id }] 
              };
            }
            return { ...newNode, id: n.id, parentId: n.parentId };
          }
          return { ...n, children: n.children.map(updateTree) };
        };
        const updated = functionTrees.map(tree => updateTree(tree));
        const finalTrees = syncTrees(updated, newNode.id, functionTrees);

        setFunctionTrees(finalTrees.map(updateNodeRecursive));
      } else {
        setFunctionTrees([...functionTrees, newNode]);
        setSelectedNodeId(newNode.id);
      }
    }
  }, [functionTrees, selectedNodeId, userFunctions, syncTrees, updateNodeRecursive]);

  // Keyboard shortcuts
  useEffect(() => {
    const handleKeyDown = (e: KeyboardEvent) => {
      if (e.target instanceof HTMLInputElement) return;

      // Clear dragged node on escape or any key that might cancel a drag
      if (e.key === 'Escape') {
        setDraggedNode(null);
        setHeldPaletteNode(null);
      }
      
      // Undo
      if ((e.ctrlKey || e.metaKey) && e.key === 'z') {
        e.preventDefault();
        undo();
      }
      // Redo
      if ((e.ctrlKey || e.metaKey) && e.key === 'y') {
        e.preventDefault();
        redo();
      }

      // Copy
      if ((e.ctrlKey || e.metaKey) && e.key === 'c' && selectedNode) {
        e.preventDefault();
        setClipboard(duplicateNode(selectedNode));
      }
      // Cut
      if ((e.ctrlKey || e.metaKey) && e.key === 'x' && selectedNodeId) {
        e.preventDefault();
        setClipboard(duplicateNode(selectedNode!));
        deleteNode(selectedNodeId);
      }
      // Paste
      if ((e.ctrlKey || e.metaKey) && e.key === 'v' && clipboard) {
        e.preventDefault();
        addNodeToTree(selectedNodeId, duplicateNode(clipboard));
      }

      if (e.key === 'Delete' && selectedNodeId) {
        deleteNode(selectedNodeId);
      }
      if (e.shiftKey && e.key === ' ' ) {
        e.preventDefault();
        setIsPlaying(p => !p);
      }
      
      // Shift+F: Focus formula bar
      if (e.shiftKey && e.key === 'F') {
        e.preventDefault();
        const input = document.getElementById('formula-input') as HTMLInputElement;
        if (input) {
          input.focus();
          input.select();
        }
      }

      // Typing on selected node
      if (selectedNodeId && !editingNodeId && !e.ctrlKey && !e.metaKey && e.key.length === 1 && /[a-zA-Z0-9.-]/.test(e.key)) {
        e.preventDefault();
        const input = document.getElementById('formula-input') as HTMLInputElement;
        if (input) {
          setFormulaValue(e.key);
          input.focus();
        }
      }
    };
    const handleDragEnd = () => {
      setDraggedNode(null);
    };

    window.addEventListener('keydown', handleKeyDown);
    window.addEventListener('dragend', handleDragEnd);
    return () => {
      window.removeEventListener('keydown', handleKeyDown);
      window.removeEventListener('dragend', handleDragEnd);
    };
  }, [selectedNodeId, selectedNode, clipboard, deleteNode, addNodeToTree, editingNodeId, undo, redo]);

  return (
    <div className="flex flex-col h-screen bg-zinc-950 text-zinc-100 font-sans overflow-hidden relative max-w-[1700px] mx-auto w-full border-x border-zinc-900 shadow-2xl">
      {/* Mobile Palette Drawer */}
      <AnimatePresence>
        {isPaletteOpen && (
          <>
            <motion.div 
              initial={{ opacity: 0 }}
              animate={{ opacity: 1 }}
              exit={{ opacity: 0 }}
              onClick={() => setIsPaletteOpen(false)}
              className="fixed inset-0 bg-black/60 z-40 md:hidden"
            />
            <motion.div 
              initial={{ x: '-100%' }}
              animate={{ x: 0 }}
              exit={{ x: '-100%' }}
              transition={{ type: 'spring', damping: 25, stiffness: 200 }}
              className="fixed left-0 top-0 bottom-0 w-64 bg-zinc-900 border-r border-zinc-800 z-50 p-4 overflow-y-auto md:hidden"
            >
              <div className="flex items-center justify-between mb-6">
                <h2 className="text-xs font-bold uppercase tracking-widest text-zinc-500">
                  {paletteCategories[selectedCategoryIndex].name}
                </h2>
                <button onClick={() => setIsPaletteOpen(false)} className="text-zinc-400 hover:text-white">
                  <ChevronLeft size={20} />
                </button>
              </div>
              {paletteCategories[selectedCategoryIndex].name === 'Sliders' ? (
                <ParameterSliders 
                  functionTrees={functionTrees}
                  parameterSliders={parameterSliders}
                  onUpdateSlider={handleUpdateSlider}
                  onToggleSlider={handleToggleSlider}
                />
              ) : (
                <NodePalette 
                  onDragStart={(node: any) => {
                    setDraggedNode(node);
                    setIsPaletteOpen(false);
                  }} 
                  onSelectNode={handlePaletteSelect}
                  onDropNode={handlePaletteDrop}
                  userFunctions={userFunctions} 
                  setUserFunctions={setUserFunctions}
                  functionTrees={functionTrees}
                  filterCategoryIndex={selectedCategoryIndex}
                  isCompact={true}
                />
              )}
            </motion.div>
          </>
        )}
      </AnimatePresence>

      {/* Upper Section: Preview Panel */}
      <div className="h-[40%] md:h-[45%] border-b border-zinc-800 p-4 flex flex-col gap-4">
        <div className="flex items-center gap-2 md:hidden mb-2">
          <button 
            onClick={() => setIsPaletteOpen(true)}
            className="p-2 bg-zinc-900 border border-zinc-800 rounded-lg text-zinc-400 hover:text-white"
          >
            <Menu size={20} />
          </button>
          <h1 className="text-sm font-bold tracking-tight">Audio Visualizer</h1>
        </div>
        <PreviewPanel 
          node={selectedNode} 
          data={compiledData} 
          currentFrame={currentFrame} 
          setCurrentFrame={setCurrentFrame}
          isPlaying={isPlaying}
          setIsPlaying={setIsPlaying}
          onFormulaSubmit={handleFormulaInput}
          previewFrequency={previewFrequency}
          setPreviewFrequency={setPreviewFrequency}
          formulaValue={formulaValue}
          setFormulaValue={setFormulaValue}
          isParamWithNoValue={isParamWithNoValue}
          formulaInputRef={formulaInputRef}
        />
      </div>

      {/* Lower Section: Palette and Tree */}
      <div className="flex-1 flex overflow-hidden pb-16 md:pb-0">
        {/* Left: Node Palette (Desktop) */}
        <div className="hidden md:flex w-1/4 border-r border-zinc-800 overflow-hidden">
          {/* Vertical Tabs */}
          <div className="w-12 border-r border-zinc-800 flex flex-col items-center py-4 gap-4 bg-zinc-900/50">
            {paletteCategories.map((cat, idx) => (
              <button
                key={cat.name}
                onClick={() => setSelectedCategoryIndex(idx)}
                className={`p-2 rounded-lg transition-colors ${selectedCategoryIndex === idx ? 'bg-zinc-800 text-green-500' : 'text-zinc-500 hover:text-zinc-300'}`}
                title={cat.name}
              >
                {cat.icon}
              </button>
            ))}
          </div>
          
          <div className="flex-1 flex flex-col overflow-hidden">
            <div className="p-4 border-b border-zinc-800/50">
              <div className="flex items-center justify-between mb-2">
                <h2 className="text-[10px] font-bold uppercase tracking-widest text-zinc-500">
                  {paletteCategories[selectedCategoryIndex].name}
                </h2>
                <div className="flex gap-1">
                  <button 
                    onClick={exportProject}
                    className="p-1 hover:bg-zinc-800 rounded text-zinc-500 hover:text-white transition-colors"
                    title="Export Project"
                  >
                    <FileDown size={14} />
                  </button>
                  <label className="p-1 hover:bg-zinc-800 rounded text-zinc-500 hover:text-white transition-colors cursor-pointer" title="Import Project">
                    <FileUp size={14} />
                    <input type="file" accept=".json" onChange={importProject} className="hidden" />
                  </label>
                  <button 
                    onClick={() => setIsShowingRequirements(true)}
                    className="p-1 hover:bg-zinc-800 rounded text-zinc-500 hover:text-white transition-colors"
                    title="View Requirements"
                  >
                    <BookOpen size={14} />
                  </button>
                </div>
              </div>
            </div>
            <div className="flex-1 overflow-y-auto p-4">
              {paletteCategories[selectedCategoryIndex].name === 'Sliders' ? (
                <ParameterSliders 
                  functionTrees={functionTrees}
                  parameterSliders={parameterSliders}
                  onUpdateSlider={handleUpdateSlider}
                  onToggleSlider={handleToggleSlider}
                />
              ) : (
                <NodePalette 
                  onDragStart={setDraggedNode} 
                  onSelectNode={handlePaletteSelect}
                  onDropNode={handlePaletteDrop}
                  userFunctions={userFunctions} 
                  setUserFunctions={setUserFunctions}
                  functionTrees={functionTrees}
                  filterCategoryIndex={selectedCategoryIndex}
                />
              )}
            </div>
          </div>
        </div>

        {/* Right: Function Tree */}
        <div className="flex-1 overflow-y-auto p-4 bg-zinc-900/30 flex flex-col">
          <div className="flex items-center justify-between mb-4 h-8">
            {heldPaletteNode ? (
              <motion.div 
                initial={{ opacity: 0 }}
                animate={{ opacity: 1 }}
                className="flex-1 flex items-center justify-between bg-green-900/20 border border-green-500/50 rounded px-3 py-1"
              >
                <div className="flex items-center gap-2">
                  <span className="text-[10px] uppercase font-bold text-green-500">Holding:</span>
                  <span className="text-sm font-mono font-bold text-white">{heldPaletteNode.name}</span>
                </div>
                <button onClick={() => setHeldPaletteNode(null)} className="text-zinc-500 hover:text-white">
                  <X size={14} />
                </button>
              </motion.div>
            ) : (
              <>
                <h2 className="text-xs font-bold uppercase tracking-widest text-zinc-500">Function Tree</h2>
                <div className="flex gap-2">
                  <button 
                    onClick={() => setIsSavingFunc(true)}
                    disabled={!selectedNode || !isSavableNode(selectedNode)}
                    className="text-[10px] bg-zinc-800 hover:bg-zinc-700 disabled:opacity-50 px-2 py-1 rounded border border-zinc-700 flex items-center gap-1"
                  >
                    <Save size={12} /> <span className="hidden sm:inline">Save Function</span>
                  </button>
                  <button 
                    onClick={() => { setFunctionTrees([]); setSelectedNodeId(null); }}
                    className="text-[10px] bg-red-900/20 hover:bg-red-900/40 text-red-400 px-2 py-1 rounded border border-red-900/50 flex items-center gap-1"
                  >
                    <Trash2 size={12} /> <span className="hidden sm:inline">Clear All</span>
                  </button>
                </div>
              </>
            )}
          </div>
          
          <div 
            className="bg-zinc-900/50 rounded-lg border border-zinc-800 p-4 flex-1 flex flex-col gap-4"
            onDragOver={(e) => e.preventDefault()}
            onClick={() => {
              if (heldPaletteNode) {
                if (heldPaletteNode.name === 'param' && !heldPaletteNode.sourceNode) {
                  setIsNamingParam({ targetId: null, replace: false });
                } else {
                  const newNode = heldPaletteNode.sourceNode || createNode(heldPaletteNode.name, heldPaletteNode.type, undefined, heldPaletteNode.userFunc);
                  addNodeToTree(null, newNode);
                }
                setHeldPaletteNode(null);
              } else {
                setSelectedNodeId(null);
              }
            }}
            onDrop={(e) => {
              e.preventDefault();
              e.stopPropagation();
              if (draggedNode) {
                if (draggedNode.name === 'param' && !draggedNode.sourceNode) {
                  setIsNamingParam({ targetId: null, replace: false });
                  return;
                }
                const newNode = draggedNode.sourceNode || createNode(draggedNode.name, draggedNode.type, undefined, draggedNode.userFunc);
                addNodeToTree(null, newNode);
                if (draggedNode.name === 'value' && !draggedNode.sourceNode) setEditingNodeId(newNode.id);
                setDraggedNode(null); // Clear after drop
              }
            }}
          >
             {functionTrees.length > 0 ? (
               functionTrees.map(tree => (
                 <div key={tree.id} className="border-b border-zinc-800/50 pb-4 last:border-0 last:pb-0">
                   <TreeView 
                     node={tree} 
                     selectedId={selectedNodeId} 
                     onSelect={setSelectedNodeId} 
                     hoveredParamName={hoveredParamName}
                     onHoverParam={setHoveredParamName}
                     onDrop={(targetId, replace, insertParent, rearrange) => {
                       if (draggedNode) {
                         if (draggedNode.name === 'param' && !draggedNode.sourceNode) {
                           setIsNamingParam({ targetId, replace });
                           return;
                         }
                         const newNode = draggedNode.sourceNode || createNode(draggedNode.name, draggedNode.type, undefined, draggedNode.userFunc);
                         addNodeToTree(targetId, newNode, replace, insertParent, rearrange);
                         if (draggedNode.name === 'value' && !draggedNode.sourceNode) setEditingNodeId(newNode.id);
                         setDraggedNode(null);
                       }
                     }}
                     onDragStart={setDraggedNode}
                     onDelete={deleteNode}
                     onAddSlider={handleAddSlider}
                     editingNodeId={editingNodeId}
                     setEditingNodeId={setEditingNodeId}
                     onUpdateConstant={updateConstant}
                     onEditTag={(id: string) => setIsNamingTag({ nodeId: id })}
                     onToggleCollapse={toggleCollapse}
                     onContextMenu={(x: number, y: number, nodeId: string) => setContextMenu({ x, y, nodeId })}
                     heldNode={heldPaletteNode}
                     onPlaceHeldNode={(targetId: string) => {
                       if (heldPaletteNode) {
                         if (heldPaletteNode.name === 'param' && !heldPaletteNode.sourceNode) {
                           setIsNamingParam({ targetId, replace: false });
                         } else {
                           const newNode = heldPaletteNode.sourceNode || createNode(heldPaletteNode.name, heldPaletteNode.type, undefined, heldPaletteNode.userFunc);
                           addNodeToTree(targetId, newNode, false);
                           if (heldPaletteNode.name === 'value' && !heldPaletteNode.sourceNode) setEditingNodeId(newNode.id);
                         }
                         setHeldPaletteNode(null);
                       }
                     }}
                   />
                 </div>
               ))
             ) : (
               <div className="h-full flex items-center justify-center text-zinc-600 italic py-20">
                 Drag a node here to start building your function
               </div>
             )}
          </div>
        </div>
      </div>

      {/* Modals */}
      <SaveFunctionModal 
        isOpen={isSavingFunc} 
        onClose={() => setIsSavingFunc(false)} 
        selectedNode={selectedNode}
        selectedFuncColor={selectedFuncColor}
        setSelectedFuncColor={setSelectedFuncColor}
        userFunctions={userFunctions}
        setUserFunctions={setUserFunctions}
        functionTrees={functionTrees}
        setFunctionTrees={setFunctionTrees}
        setSelectedNodeId={setSelectedNodeId}
      />

      <NamingTagModal 
        isOpen={!!isNamingTag} 
        onClose={() => setIsNamingTag(null)} 
        onUpdateTag={updateTag}
        nodeId={isNamingTag?.nodeId || ''}
      />

      <NamingParamModal 
        isOpen={!!isNamingParam} 
        onClose={() => setIsNamingParam(null)} 
        onAddParam={(targetId, name, replace) => {
          const newNode = createNode(name, 'param');
          addNodeToTree(targetId, newNode, replace);
        }}
        targetId={isNamingParam?.targetId || null}
        replace={isNamingParam?.replace || false}
      />

      <RequirementsModal 
        isOpen={isShowingRequirements}
        onClose={() => setIsShowingRequirements(false)}
      />

      {contextMenu && (
        <ContextMenu 
          {...contextMenu} 
          onClose={() => setContextMenu(null)} 
          onAction={handleContextMenuAction}
          node={(() => {
            const findNode = (nodes: Node[], targetId: string): Node | null => {
              for (const n of nodes) {
                if (n.id === targetId) return n;
                const found = findNode(n.children, targetId);
                if (found) return found;
              }
              return null;
            };
            return findNode(functionTrees, contextMenu.nodeId);
          })()}
          clipboard={clipboard}
        />
      )}

      {/* Mobile Bottom Category Selector */}
      <div className="fixed bottom-0 left-0 right-0 h-16 bg-zinc-900 border-t border-zinc-800 flex items-center justify-around px-2 z-30 md:hidden">
        {paletteCategories.map((cat, idx) => (
          <button
            key={cat.name}
            onClick={() => {
              setSelectedCategoryIndex(idx);
              setIsPaletteOpen(true);
            }}
            className={`flex flex-col items-center gap-1 transition-colors ${
              selectedCategoryIndex === idx && isPaletteOpen ? 'text-green-500' : 'text-zinc-500 hover:text-zinc-300'
            }`}
          >
            {cat.icon}
            <span className="text-[10px] font-medium">{cat.name}</span>
          </button>
        ))}
      </div>
    </div>
  );
}





