#pragma once

#include "Node.h"

#include <string>
#include <vector>

namespace fd2
{

struct TextSpan
{
    uint64_t id = 0;
    int start = 0; // byte offsets into the printed text
    int end = 0;
    NodeKind kind = NodeKind::Empty;
};

struct PrintResult
{
    std::string text;
    std::vector<TextSpan> spans; // one per node, outer nodes before inner ones

    /** The innermost node whose span contains this byte offset, or 0. */
    uint64_t nodeAt (int offset) const;
    const TextSpan* spanFor (uint64_t id) const;
};

PrintResult printFormula (const Node& root);
std::string toText (const Node& root);
std::string formatNumber (double v);

} // namespace fd2
