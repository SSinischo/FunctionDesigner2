#include "Printer.h"

#include "Library.h"

#include <cmath>
#include <cstdio>

namespace fd2
{

std::string formatNumber (double v)
{
    if (! std::isfinite (v))
        return "0";

    if (v == 0.0)
        return "0";

    char buf[64];

    if (std::abs (v) < 1e12 && v == std::floor (v))
        std::snprintf (buf, sizeof (buf), "%.0f", v);
    else
        std::snprintf (buf, sizeof (buf), "%.6g", v);

    return buf;
}

namespace
{
    constexpr int kLeafPrecedence = 10;
    constexpr int kUnaryPrecedence = 6;

    int precedenceOf (const Node& n, const Library& lib)
    {
        if (n.bypassed)
            return kLeafPrecedence;

        if (n.kind == NodeKind::Number)
            return n.number < 0.0 ? kUnaryPrecedence : kLeafPrecedence;

        if (n.kind == NodeKind::Operator)
            if (auto* o = lib.operatorFor (n))
                return o->precedence;

        return kLeafPrecedence;
    }

    class Printer
    {
    public:
        explicit Printer (const Library& l) : lib (l) {}

        PrintResult result;

        void print (const Node& n)
        {
            const size_t spanIndex = result.spans.size();
            result.spans.push_back ({ n.id, (int) result.text.size(), 0, n.kind });

            if (n.bypassed && n.canBypass())
            {
                result.text += "~";

                if (n.kind == NodeKind::Operator)
                {
                    result.text += "(";
                    printBody (n);
                    result.text += ")";
                }
                else
                {
                    printBody (n);
                }
            }
            else
            {
                printBody (n);
            }

            result.spans[spanIndex].end = (int) result.text.size();
        }

    private:
        const Library& lib;

        void printChild (const Node& child, bool parens)
        {
            if (parens)
            {
                result.text += "(";
                print (child);
                result.text += ")";
            }
            else
            {
                print (child);
            }
        }

        void printBody (const Node& n)
        {
            switch (n.kind)
            {
                case NodeKind::Number:   result.text += formatNumber (n.number); break;
                case NodeKind::Variable:
                case NodeKind::Param:    result.text += n.name; break;
                case NodeKind::Empty:    result.text += "_"; break;

                case NodeKind::Call:
                {
                    result.text += n.name + "(";

                    size_t last = n.children.size();
                    while (last > 0 && n.children[last - 1] && n.children[last - 1]->kind == NodeKind::Empty)
                        --last;

                    for (size_t i = 0; i < last; ++i)
                    {
                        if (i > 0)
                            result.text += ", ";

                        if (n.children[i])
                            print (*n.children[i]);
                        else
                            result.text += "_";
                    }

                    result.text += ")";
                    break;
                }

                case NodeKind::Operator:
                {
                    auto* def = lib.operatorFor (n);
                    const int prec = def != nullptr ? def->precedence : kUnaryPrecedence;
                    const bool rightAssoc = def != nullptr && def->rightAssoc;

                    if (n.children.size() == 1)
                    {
                        const auto& c = *n.children[0];
                        result.text += (n.name == "neg") ? "-" : n.name;
                        const int cp = precedenceOf (c, lib);
                        printChild (c, cp < kUnaryPrecedence || (c.kind == NodeKind::Number && c.number < 0.0)
                                           || (c.kind == NodeKind::Operator && c.children.size() == 1));
                        break;
                    }

                    if (n.children.size() != 2)
                    {
                        result.text += "_";
                        break;
                    }

                    const auto& a = *n.children[0];
                    const auto& b = *n.children[1];
                    const int pa = precedenceOf (a, lib);
                    const int pb = precedenceOf (b, lib);

                    printChild (a, pa < prec || (pa == prec && rightAssoc));

                    if (n.name == "^")
                        result.text += "^";
                    else
                        result.text += " " + n.name + " ";

                    printChild (b, pb < prec || (pb == prec && ! rightAssoc));
                    break;
                }
            }
        }
    };
} // namespace

uint64_t PrintResult::nodeAt (int offset) const
{
    uint64_t best = 0;
    int bestLen = 1 << 30;

    for (auto& s : spans)
    {
        if (offset >= s.start && offset < s.end && (s.end - s.start) <= bestLen)
        {
            best = s.id;
            bestLen = s.end - s.start;
        }
    }

    return best;
}

const TextSpan* PrintResult::spanFor (uint64_t id) const
{
    for (auto& s : spans)
        if (s.id == id)
            return &s;

    return nullptr;
}

PrintResult printFormula (const Node& root)
{
    Printer p (Library::instance());
    p.print (root);
    return std::move (p.result);
}

std::string toText (const Node& root)
{
    return printFormula (root).text;
}

} // namespace fd2
