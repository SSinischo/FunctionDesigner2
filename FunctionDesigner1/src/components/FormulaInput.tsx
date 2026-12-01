import React, { useRef } from 'react';
import { PERIODIC_FUNCS, UNARY_FUNCS, SPECIAL_FUNCS } from '../engine/math';
import { getFormulaTheme } from '../utils/nodeUtils';

interface FormulaInputProps {
  value: string;
  onChange: (e: React.ChangeEvent<HTMLInputElement>) => void;
  onKeyDown: (e: React.KeyboardEvent<HTMLInputElement>) => void;
  placeholder?: string;
  className?: string;
  isParamWithNoValue?: boolean;
}

/**
 * A specialized input field for mathematical formulas.
 * 
 * It uses a hidden input field for typing and a visible overlay for syntax highlighting.
 * This is like a mini-IDE for formulas.
 */
export const FormulaInput = React.forwardRef<HTMLInputElement, FormulaInputProps>(
  ({ value, onChange, onKeyDown, placeholder, className, isParamWithNoValue }, ref) => {
    const displayRef = useRef<HTMLDivElement>(null);

    // Lists of known constants and functions for syntax highlighting
    const knownConstants = ['pi', 'e', 'w', 'x', 'y', 'z', 'rand'];
    const knownFunctions = [
      ...Object.keys(PERIODIC_FUNCS), 
      ...Object.keys(UNARY_FUNCS), 
      ...Object.keys(SPECIAL_FUNCS), 
      'pow', 'if'
    ];

    const theme = getFormulaTheme();

    /**
     * Tokenizes the input string and returns styled React elements.
     * 
     * This is similar to a Python regex-based tokenizer (e.g., re.split).
     */
    const renderStyledText = (text: string) => {
      if (!text) return <span className="text-zinc-500">{placeholder}</span>;
      
      // Split the text into tokens (words, numbers, operators, etc.)
      const tokens = text.split(/([a-zA-Z_][a-zA-Z0-9._]*|[0-9.]+|[+\-*/^<>()&|,!?: ]|\u200B|\s+)/g);
      let isUnderlined = false;
      
      return tokens.map((token, i) => {
        if (!token) return null;
        
        // Zero-width space (\u200B) is used as a toggle for underlining (e.g., for error highlighting)
        if (token === '\u200B') {
          isUnderlined = !isUnderlined;
          return null;
        }
        
        const underlineClass = isUnderlined ? 'border-b border-zinc-500/40' : '';
        
        // Style identifiers (variables, functions, parameters)
        if (/^[a-zA-Z_][a-zA-Z0-9._]*$/.test(token)) {
          if (token === 'w' || token === 'x') return <span key={i} className={`${theme.time} ${underlineClass}`}>{token}</span>;
          if (token === 'y' || token === 'z') return <span key={i} className={`${theme.frame} ${underlineClass}`}>{token}</span>;
          if (['pi', 'e', 'rand'].includes(token)) return <span key={i} className={`${theme.math} ${underlineClass}`}>{token}</span>;
          if (knownFunctions.includes(token)) return <span key={i} className={`${theme.func} ${underlineClass}`}>{token}</span>;
          if (knownConstants.includes(token)) return <span key={i} className={`${theme.math} ${underlineClass}`}>{token}</span>;
          
          // If it's not a known function or constant, it's treated as a user-defined parameter
          return <span key={i} className={`${theme.param} ${underlineClass}`}>{token}</span>;
        }
        
        // Style numbers
        if (/^[0-9.]+$/.test(token)) {
          return <span key={i} className={`${theme.number} ${underlineClass}`}>{token}</span>;
        }
        
        // Style operators
        if (/[+\-*/^<>()&|,!?:]/.test(token)) {
          return <span key={i} className={`${theme.operator} ${underlineClass}`}>{token}</span>;
        }
        
        return <span key={i} className={`${theme.default} ${underlineClass}`}>{token}</span>;
      });
    };

    /**
     * Syncs the scroll position of the hidden input and the visible display overlay.
     */
    const handleScroll = (e: React.UIEvent<HTMLInputElement>) => {
      if (displayRef.current) {
        displayRef.current.scrollLeft = (e.target as HTMLInputElement).scrollLeft;
      }
    };

    return (
      <div className={`relative flex items-center bg-zinc-900 border rounded transition-colors ${className} ${isParamWithNoValue ? 'border-green-500 ring-1 ring-green-500/50' : 'border-zinc-800 focus-within:border-zinc-600'}`}>
        {/* Visible overlay for syntax highlighting */}
        <div 
          ref={displayRef}
          className="absolute inset-0 px-3 py-1.5 text-sm font-mono pointer-events-none whitespace-pre overflow-hidden flex items-center"
          aria-hidden="true"
        >
          <div className="flex items-center">{renderStyledText(value)}</div>
        </div>
        
        {/* Hidden input for actual typing and focus */}
        <input 
          id="formula-input"
          ref={ref}
          value={value}
          onChange={onChange}
          onKeyDown={onKeyDown}
          onScroll={handleScroll}
          onCopy={(e) => {
            // Remove zero-width spaces when copying to clipboard
            const selection = window.getSelection()?.toString();
            if (selection) {
              e.preventDefault();
              const cleanText = selection.replace(/\u200B/g, '');
              e.clipboardData.setData('text/plain', cleanText);
            }
          }}
          className="w-full bg-transparent border-none px-3 py-1.5 text-sm font-mono text-transparent caret-white focus:outline-none z-10"
          placeholder={placeholder}
        />
      </div>
    );
  }
);

FormulaInput.displayName = 'FormulaInput';
