#pragma once

#include "Node.h"

#include <string>

namespace fd2
{

class Library;

struct ParseResult
{
    NodePtr root;
    std::string error;   // empty on success
    int errorPosition = -1;

    bool ok() const noexcept { return root != nullptr && error.empty(); }
};

/**
    Parses formula text into a tree.

    Syntax summary:
      numbers 0.5, 2e-3      variables phase frame harmonic drawn rand pi tau e
                             (x = phase, z = frame)
      operators + - * / % ^ < > <= >= == != && || ! and unary minus
      calls name(a, b)       a call with missing trailing inputs gets empty slots; a bare
                             function name (e.g. "saw") is a call with all inputs empty
      _                      an empty slot (uses the slot's default)
      ~expr                  a bypassed node (passes its first input through)
      2phase, 3(x + 1)       implicit multiplication
    Any other identifier is a user parameter.
*/
ParseResult parseFormula (const std::string& text, const Library& library);
ParseResult parseFormula (const std::string& text);

} // namespace fd2
