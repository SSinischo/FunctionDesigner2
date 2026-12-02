#include "Completion.h"

#include <algorithm>
#include <cctype>

namespace fd2
{

namespace
{
    bool isIdentChar (char c) { return std::isalnum ((unsigned char) c) || c == '_'; }

    std::string lower (std::string s)
    {
        std::transform (s.begin(), s.end(), s.begin(), [] (unsigned char c) { return (char) std::tolower (c); });
        return s;
    }

    CompletionItem itemFor (const FunctionDef& f)
    {
        CompletionItem i;
        i.kind = CompletionItem::Kind::Function;
        i.name = f.name;
        i.category = f.category;
        i.signature = f.signature();
        i.description = f.description;
        i.argCount = (int) f.args.size();
        return i;
    }

    CompletionItem itemFor (const VariableDef& v)
    {
        CompletionItem i;
        i.kind = v.isConstant ? CompletionItem::Kind::Constant : CompletionItem::Kind::Variable;
        i.name = v.name;
        i.category = v.category;
        i.description = v.description;
        return i;
    }

    CompletionItem parameterItem (const std::string& name)
    {
        CompletionItem i;
        i.kind = CompletionItem::Kind::Parameter;
        i.name = name;
        i.description = "Parameter, controlled by its knob in the Parameters panel.";
        return i;
    }
} // namespace

WordAtCaret wordAtCaret (const std::string& text, int caret)
{
    const int n = (int) text.size();
    caret = std::clamp (caret, 0, n);

    int start = caret;
    while (start > 0 && isIdentChar (text[(size_t) start - 1]))
        --start;

    int end = caret;
    while (end < n && isIdentChar (text[(size_t) end]))
        ++end;

    WordAtCaret w;
    // Something must be typed already, and a name starts with a letter (so "2e" or "_" never completes).
    if (start == caret || ! std::isalpha ((unsigned char) text[(size_t) start]))
        return w;

    w.valid = true;
    w.start = start;
    w.end = end;
    w.prefix = text.substr ((size_t) start, (size_t) (caret - start));
    return w;
}

CompletionList completionsAtCaret (const std::string& text, int caret, const std::vector<std::string>& parameterNames,
                                   const Library& library, size_t maxItems)
{
    CompletionList out;
    out.word = wordAtCaret (text, caret);
    if (! out.word.valid)
        return out;

    const auto prefix = lower (out.word.prefix);
    struct Match { int rank; CompletionItem item; };
    std::vector<Match> matches;

    auto consider = [&] (CompletionItem item)
    {
        const auto name = lower (item.name);
        const auto at = name.find (prefix);
        if (at == std::string::npos || (at > 0 && prefix.size() < 2)) // anywhere in the name only once two letters are typed
            return;

        matches.push_back ({ name == prefix ? 0 : (at == 0 ? 1 : 2), std::move (item) });
    };

    for (auto& f : library.functions())
        if (! f.isSample) // sample() comes from importing audio
            consider (itemFor (f));

    for (auto& v : library.variables())
        consider (itemFor (v));

    for (auto& p : parameterNames)
        consider (parameterItem (p));

    std::stable_sort (matches.begin(), matches.end(), [] (const Match& a, const Match& b)
    {
        if (a.rank != b.rank)
            return a.rank < b.rank;
        if (a.item.name.size() != b.item.name.size())
            return a.item.name.size() < b.item.name.size();
        return a.item.name < b.item.name;
    });

    // Nothing to add when the word is already complete: a lone variable, or a function that already has its '('.
    if (matches.size() == 1 && matches[0].item.name == out.word.prefix)
    {
        const bool hasParen = (size_t) out.word.end < text.size() && text[(size_t) out.word.end] == '(';
        if (matches[0].item.kind != CompletionItem::Kind::Function || hasParen)
            return out;
    }

    for (auto& m : matches)
    {
        if (out.items.size() >= maxItems)
            break;
        out.items.push_back (std::move (m.item));
    }

    return out;
}

CallAtCaret callAtCaret (const std::string& text, int caret, const Library& library)
{
    caret = std::clamp (caret, 0, (int) text.size());

    int depth = 0, commas = 0;
    for (int i = caret - 1; i >= 0; --i)
    {
        const char c = text[(size_t) i];
        if (c == ')')
        {
            ++depth;
        }
        else if (c == ',' && depth == 0)
        {
            ++commas;
        }
        else if (c == '(')
        {
            if (depth > 0)
            {
                --depth;
                continue;
            }

            int end = i;
            while (end > 0 && text[(size_t) end - 1] == ' ')
                --end;

            int start = end;
            while (start > 0 && isIdentChar (text[(size_t) start - 1]))
                --start;

            if (start < end)
                if (auto* f = library.function (text.substr ((size_t) start, (size_t) (end - start))))
                    return { f, commas, start };

            commas = 0; // plain grouping parentheses: look at the call around them
        }
    }

    return {};
}

CompletionResult applyCompletion (const std::string& text, const WordAtCaret& word, const CompletionItem& item)
{
    const auto before = text.substr (0, (size_t) word.start) + item.name;
    const auto after = text.substr ((size_t) word.end);
    CompletionResult r;

    if (item.kind != CompletionItem::Kind::Function)
    {
        r.text = before + after;
        r.caret = (int) before.size();
    }
    else if (! after.empty() && after[0] == '(')
    {
        r.text = before + after;
        r.caret = (int) before.size() + 1;
    }
    else
    {
        r.text = before + "()" + after;
        r.caret = (int) before.size() + (item.argCount > 0 ? 1 : 2);
    }

    return r;
}

bool shouldStepOverClosingParen (const std::string& text, int caret)
{
    if (caret < 0 || (size_t) caret >= text.size() || text[(size_t) caret] != ')')
        return false;

    int open = 0;
    for (int i = 0; i < caret; ++i)
        open += text[(size_t) i] == '(' ? 1 : (text[(size_t) i] == ')' ? -1 : 0);

    return open > 0;
}

} // namespace fd2
