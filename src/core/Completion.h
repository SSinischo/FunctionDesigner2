#pragma once

#include "Library.h"

#include <string>
#include <vector>

namespace fd2
{

/**
    The logic behind the formula editors' autocomplete: what is being typed at the caret, what it could
    complete to, and which function call the caret is inside. No UI, so it is unit-tested on its own.
*/

/** One thing a word can be completed to. */
struct CompletionItem
{
    enum class Kind { Function, Variable, Constant, Parameter };

    Kind kind = Kind::Variable;
    std::string name;
    Category category = Category::Variable;
    std::string signature; // functions: name(input, input...)
    std::string description;
    int argCount = 0;
};

/** The identifier being typed: [start, end) is the whole word, prefix is what sits before the caret. */
struct WordAtCaret
{
    bool valid = false;
    int start = 0;
    int end = 0;
    std::string prefix;
};

WordAtCaret wordAtCaret (const std::string& text, int caret);

struct CompletionList
{
    WordAtCaret word;
    std::vector<CompletionItem> items; // best match first
};

/** Functions, variables and parameters matching the word before the caret. Empty when nothing is worth offering. */
CompletionList completionsAtCaret (const std::string& text, int caret, const std::vector<std::string>& parameterNames,
                                   const Library& library, size_t maxItems = 8);

/** The function call the caret is inside, and which of its inputs the caret is in. */
struct CallAtCaret
{
    const FunctionDef* function = nullptr;
    int argIndex = 0;
    int nameStart = 0;
};

CallAtCaret callAtCaret (const std::string& text, int caret, const Library& library);

struct CompletionResult
{
    std::string text;
    int caret = 0;
};

/** Replaces the word with the item. A function gets its parentheses, with the caret inside when it has inputs. */
CompletionResult applyCompletion (const std::string& text, const WordAtCaret& word, const CompletionItem& item);

/** True when typing ')' should step over the ')' after the caret instead of adding another. */
bool shouldStepOverClosingParen (const std::string& text, int caret);

} // namespace fd2
