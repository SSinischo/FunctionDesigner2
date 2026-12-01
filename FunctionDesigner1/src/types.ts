export type NodeType = 
  | 'constant' 
  | 'binary_op' 
  | 'ternary_op' 
  | 'periodic_func' 
  | 'unary_func' 
  | 'special_func' 
  | 'user_func' 
  | 'param';

export interface Node {
  id: string;
  type: NodeType;
  name: string; // e.g., 'sin', '+', 'pi', '0.5'
  value?: number; // For user-defined constants
  children: Node[];
  parentId?: string;
  isValid: boolean;
  formula: string;
  tag?: string;
  defaultTag?: string;
  color?: string;
  isCollapsed?: boolean;
  isLocked?: boolean;
  errorType?: 'self' | 'child';
  isParamMissing?: boolean;
  // Evaluation results: [frame][sample]
  data?: Float32Array[]; 
}

export const RESOLUTION_X = 512;
export const RESOLUTION_Y = 256;
export const INITIAL_FREQ = 440;
export const GRID_LINES_X = 16;
export const GRID_LINES_Y = 8;

export interface UserFunction {
  id: string;
  name: string;
  root: Node;
  params: string[]; // Names of param nodes
  paramTags?: string[];
  defaultParams?: (string | number | undefined)[];
  tag?: string;
  color?: string;
}

export interface ParameterSlider {
  name: string;
  min: number;
  max: number;
  value: number;
  isActive: boolean;
}
