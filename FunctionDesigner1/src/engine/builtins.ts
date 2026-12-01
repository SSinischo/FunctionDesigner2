import { Node, UserFunction } from '../types';
import { parseFormula, updateNodeRecursive } from './math';

function createBuiltin(name: string, formula: string, params: string[], tag?: string, paramTags?: string[], defaultParams?: (string | number)[]): UserFunction {
  const root = parseFormula(formula);
  if (!root) throw new Error(`Failed to parse builtin formula for ${name}: ${formula}`);
  
  // Strip params children to make them placeholders
  const stripParams = (n: Node, parent?: Node): Node => {
    const isIfChild = parent?.type === 'ternary_op' && parent?.name === 'if';
    if (n.type === 'param' && !isIfChild) return { ...n, children: [] };
    return { ...n, children: n.children.map(c => stripParams(c, n)) };
  };

  return {
    id: `builtin_${name}`,
    name,
    root: updateNodeRecursive(stripParams(root)),
    params,
    paramTags,
    defaultParams,
    tag
  };
}

export const BUILTIN_FUNCTIONS: UserFunction[] = [
  createBuiltin('clamp', 'v < lo ? lo : (v > hi ? hi : v)', ['v', 'lo', 'hi'], 
    'Clamps value between low and high', ['Input value', 'Lower bound', 'Upper bound'], ['x', 'z * 0.5', 'y * 0.5']),
  
  createBuiltin('lerp', 'a + (b - a) * t', ['a', 'b', 't'], 
    'Linear interpolation', ['Start value', 'End value', 'Interpolation factor (0-1)'], [-1, 1, 'y']),
  
  createBuiltin('inv_lerp', '(v - a) / (b - a)', ['a', 'b', 'v'], 
    'Inverse linear interpolation', ['Start value', 'End value', 'Current value'], [-1, 1, 'x']),
  
  createBuiltin('remap', 'o0 + (o1 - o0) * ((v - i0) / (i1 - i0))', ['v', 'i0', 'i1', 'o0', 'o1'], 
    'Maps value from one range to another', ['Input value', 'Input start', 'Input end', 'Output start', 'Output end'], ['x', -1, 1, 'z', 'y']),
  
  createBuiltin('smoothstep', '((max(0, min(1, (v - e0) / (e1 - e0))))^2) * (3 - 2 * (max(0, min(1, (v - e0) / (e1 - e0)))))', ['v', 'e0', 'e1'], 
    'Smooth interpolation between edges', ['Input value', 'Edge 0', 'Edge 1'], ['x', 'z * 0.5', 'y * 0.5']),
  
  createBuiltin('saturate', 'v < 0 ? 0 : (v > 1 ? 1 : v)', ['v'], 
    'Clamps value between 0 and 1', ['Input value'], ['x + y']),
  
  createBuiltin('rect', 'abs(v - c) < (w / 2) ? 1 : 0', ['v', 'c', 'w'], 
    'Rectangular pulse / window', ['Input value', 'Center position', 'Width'], ['x', 'z * 0.5', 'y']),
  
  createBuiltin('pulse', '((max(0, min(1, (v - s) / f)))^2 * (3 - 2 * (max(0, min(1, (v - s) / f))))) * (1 - ((max(0, min(1, (v - (e - f)) / f)))^2 * (3 - 2 * (max(0, min(1, (v - (e - f)) / f))))))', ['v', 's', 'e', 'f'], 
    'Smooth pulse with fade-in/out', ['Input value', 'Start', 'End', 'Fade width'], ['x', 'z * 0.5', 'y * 0.5', 0.1]),
  
  createBuiltin('mirror', 'c - abs(v - c)', ['v', 'c'], 
    'Mirrors value around center', ['Input value', 'Center point'], ['x', 'z']),
  
  createBuiltin('quantize', 'rint(v * s) / s', ['v', 's'], 
    'Reduces resolution / steps', ['Input value', 'Number of steps'], ['x', '4 + y * 12']),
  
  createBuiltin('step', 'v >= edge ? 1 : 0', ['v', 'edge'], 
    'Heaviside step function', ['Input value', 'Edge threshold'], ['x', 'z']),
  
  createBuiltin('sigmoid', '1 / (1 + exp(-v))', ['v'], 
    'S-shaped logistic function', ['Input value'], ['x * (2 + y * 8)']),
  
  createBuiltin('gaussian', 'exp(-((v - m) / s)^2)', ['v', 'm', 's'], 
    'Normal distribution curve', ['Input value', 'Mean / Center', 'Standard deviation / Width'], ['x', 'z', '0.2 + y * 0.8']),
  
  createBuiltin('dist_2d', 'sqrt((x1 - x2)^2 + (y1 - y2)^2)', ['x1', 'y1', 'x2', 'y2'], 
    'Euclidean distance between points', ['X1', 'Y1', 'X2', 'Y2'], ['x', 'y', 'z', 'z']),
  
  createBuiltin('fade_in', '((max(0, min(1, (v - s) / w)))^2) * (3 - 2 * (max(0, min(1, (v - s) / w))))', ['v', 's', 'w'], 
    'Smooth fade-in transition', ['Input value', 'Start position', 'Fade width'], ['x', 'z', 'y + 1']),
  
  createBuiltin('fade_out', '1 - (((max(0, min(1, (v - (e - w)) / w)))^2) * (3 - 2 * (max(0, min(1, (v - (e - w)) / w)))))', ['v', 'e', 'w'], 
    'Smooth fade-out transition', ['Input value', 'End position', 'Fade width'], ['x', 'y', 'y']),
  
  createBuiltin('skew_x', 'v + amt * y', ['v', 'amt'], 
    'Horizontal skew / shear', ['X coordinate', 'Skew amount'], ['x', 'z']),
  
  createBuiltin('skew_y', 'v + amt * x', ['v', 'amt'], 
    'Vertical skew / shear', ['Y coordinate', 'Skew amount'], ['y', 'z']),
  
  createBuiltin('soft_clip', 'abs(v) < t ? v : sign(v) * (t + (1 - t) * tanh((abs(v) - t) / (1 - t)))', ['v', 't'], 
    'Soft saturation / clipping', ['Input value', 'Threshold'], ['x * (1 + y * 4)', 0.5]),
  
  createBuiltin('bias', 'v / ((1 / b - 2) * (1 - v) + 1)', ['v', 'b'], 
    'Schlick bias function', ['Input value (0-1)', 'Bias amount (0-1)'], ['w', '0.1 + y * 0.8']),
  
  createBuiltin('gain', 'v < 0.5 ? (v * 2 / ((1 / g - 2) * (1 - v * 2) + 1) / 2) : (1 - (1 - v) * 2 / ((1 / g - 2) * (1 - (1 - v) * 2) + 1) / 2)', ['v', 'g'], 
    'Schlick gain function', ['Input value (0-1)', 'Gain amount (0-1)'], ['w', '0.1 + y * 0.8']),
  
  createBuiltin('tri_wave', 'abs(abs(v * f) - rint(v * f)) * 4 - 1', ['v', 'f'], 
    'Triangle waveform', ['Input value', 'Frequency'], ['x', '1 + y * 4']),
  
  createBuiltin('sq_wave', 'sin(v * f * pi) >= 0 ? 1 : -1', ['v', 'f'], 
    'Square waveform', ['Input value', 'Frequency'], ['x', '1 + y * 4']),
  
  createBuiltin('wrap', 'v - s * rint(v / s - 0.5)', ['v', 's'], 
    'Wraps value within range', ['Input value', 'Range size'], ['x', '0.2 + y * 0.8']),
  
  createBuiltin('bend', 'v ^ (2 ^ amt)', ['v', 'amt'], 
    'Non-linear curve bending', ['Input value', 'Bend amount'], ['w', 'z * 2']),
  
  createBuiltin('sync', '(v * f) - rint(v * f - 0.5)', ['v', 'f'], 
    'Hard sync sawtooth oscillator', ['Input value', 'Frequency'], ['x', '1 + y * 4']),
  
  createBuiltin('bit_crush', 'rint(v * (2 ^ bits)) / (2 ^ bits)', ['v', 'bits'], 
    'Digital resolution reduction', ['Input value', 'Bit depth'], ['x', '1 + y * 7']),
  
  createBuiltin('s_curve', 'v * v * (3 - 2 * v)', ['v'], 
    'Standard cubic S-curve', ['Input value (0-1)'], ['w']),

  createBuiltin('select', 'v < t ? a : b', ['v', 't', 'a', 'b'],
    'Select between two values based on threshold', ['Input value', 'Threshold', 'Value if less', 'Value if greater'], ['x', 'z', -1, 1]),

  createBuiltin('gate', 'v > t ? v : 0', ['v', 't'],
    'Passes value if above threshold, else 0', ['Input value', 'Threshold'], ['x', 'z']),

  createBuiltin('bipolar', 'v >= 0 ? 1 : -1', ['v'],
    'Converts value to -1 or 1', ['Input value'], ['sin(x * pi * (1 + y * 4))']),
];

export const FILTER_FUNCTIONS: UserFunction[] = [
  createBuiltin('low_pass', 'x < cutoff ? 1 : 0', ['cutoff'],
    'Hard low-pass filter', ['Cutoff frequency (-1 to 1)'], [0]),
    
  createBuiltin('high_pass', 'x > cutoff ? 1 : 0', ['cutoff'],
    'Hard high-pass filter', ['Cutoff frequency (-1 to 1)'], [0]),
    
  createBuiltin('band_pass', 'abs(x - center) < width / 2 ? 1 : 0', ['center', 'width'],
    'Hard band-pass filter', ['Center frequency', 'Bandwidth'], [0, 0.5]),
    
  createBuiltin('notch', 'abs(x - center) < width / 2 ? 0 : 1', ['center', 'width'],
    'Hard notch (band-stop) filter', ['Center frequency', 'Bandwidth'], [0, 0.2]),
    
  createBuiltin('smooth_bp', 'abs(x - center) < width ? cos((x - center) / width * (pi / 2)) : 0', ['center', 'width'],
    'Smooth cosine band-pass filter', ['Center frequency', 'Bandwidth'], [0, 0.5]),
    
  createBuiltin('dual_band', '(abs(x - c1) < w1 / 2 || abs(x - c2) < w2 / 2) ? 1 : 0', ['c1', 'w1', 'c2', 'w2'],
    'Two-band band-pass filter', ['Center 1', 'Width 1', 'Center 2', 'Width 2'], [-0.5, 0.3, 0.5, 0.3]),
    
  createBuiltin('dual_notch', '(abs(x - c1) < w1 / 2 || abs(x - c2) < w2 / 2) ? 0 : 1', ['c1', 'w1', 'c2', 'w2'],
    'Two-band notch filter', ['Center 1', 'Width 1', 'Center 2', 'Width 2'], [-0.5, 0.2, 0.5, 0.2]),
    
  createBuiltin('comb', 'abs(sin(x * pi * teeth))', ['teeth'],
    'Comb filter effect', ['Number of teeth'], [8]),
    
  createBuiltin('window', 'x - offset < -width ? 0 : (x - offset > width ? 0 : cos((x - offset) / width * (pi / 2)))', ['offset', 'width'],
    'Windowing function (similar to user example)', ['Offset', 'Width'], [0, 0.5]),
];
