#include "Parser.h"

#include "Library.h"

#include <cctype>
#include <cstdlib>
#include <vector>

namespace fd2
{

namespace
{
    enum class Tok { Number, Ident, Op, LParen, RParen, Comma, Underscore, Tilde, End };

    struct Token
    {
        Tok type = Tok::End;
        std::string text;
        double value = 0.0;
        int pos = 0;
    };

    struct ParseError
    {
        std::string message;
        int pos;
    };

    std::vector<Token> tokenize (const std::string& s)
    {
        std::vector<Token> out;
        size_t i = 0;

        auto push = [&] (Tok t, std::string text, int pos, double v = 0.0)
        {
            Token tok;
            tok.type = t;
            tok.text = std::move (text);
            tok.pos = pos;
            tok.value = v;
            out.push_back (std::move (tok));
        };

        while (i < s.size())
        {
            const auto c = (unsigned char) s[i];
            const int start = (int) i;

            if (std::isspace (c))
            {
                ++i;
                continue;
            }

            // Pretty operator glyphs that people may paste back in.
            if (s.compare (i, 2, "\xC3\x97") == 0) { push (Tok::Op, "*", start); i += 2; continue; }      // ×
            if (s.compare (i, 2, "\xC3\xB7") == 0) { push (Tok::Op, "/", start); i += 2; continue; }      // ÷
            if (s.compare (i, 3, "\xE2\x88\x92") == 0) { push (Tok::Op, "-", start); i += 3; continue; }  // −

            if (std::isdigit (c) || (c == '.' && i + 1 < s.size() && std::isdigit ((unsigned char) s[i + 1])))
            {
                size_t j = i;
                while (j < s.size() && std::isdigit ((unsigned char) s[j])) ++j;
                if (j < s.size() && s[j] == '.')
                {
                    ++j;
                    while (j < s.size() && std::isdigit ((unsigned char) s[j])) ++j;
                }

                // Exponent only when followed by digits, so "2e" stays "2 * e".
                if (j < s.size() && (s[j] == 'e' || s[j] == 'E'))
                {
                    size_t k = j + 1;
                    if (k < s.size() && (s[k] == '+' || s[k] == '-')) ++k;
                    if (k < s.size() && std::isdigit ((unsigned char) s[k]))
                    {
                        while (k < s.size() && std::isdigit ((unsigned char) s[k])) ++k;
                        j = k;
                    }
                }

                auto text = s.substr (i, j - i);
                push (Tok::Number, text, start, std::strtod (text.c_str(), nullptr));
                i = j;
                continue;
            }

            if (std::isalpha (c) || c == '_')
            {
                size_t j = i;
                while (j < s.size() && (std::isalnum ((unsigned char) s[j]) || s[j] == '_')) ++j;
                auto text = s.substr (i, j - i);
                push (text == "_" ? Tok::Underscore : Tok::Ident, text, start);
                i = j;
                continue;
            }

            if (c == '(') { push (Tok::LParen, "(", start); ++i; continue; }
            if (c == ')') { push (Tok::RParen, ")", start); ++i; continue; }
            if (c == ',') { push (Tok::Comma, ",", start); ++i; continue; }
            if (c == '~') { push (Tok::Tilde, "~", start); ++i; continue; }

            static const char* twoChar[] = { "<=", ">=", "==", "!=", "&&", "||", "**" };
            bool matched = false;
            for (auto* t : twoChar)
            {
                if (s.compare (i, 2, t) == 0)
                {
                    push (Tok::Op, std::string (t) == "**" ? "^" : t, start);
                    i += 2;
                    matched = true;
                    break;
                }
            }
            if (matched)
                continue;

            if (std::string ("+-*/%^<>!").find ((char) c) != std::string::npos)
            {
                push (Tok::Op, std::string (1, (char) c), start);
                ++i;
                continue;
            }

            if (c == '=')
                throw ParseError { "Use == to compare (a single = is not allowed)", start };

            throw ParseError { std::string ("Unexpected character '") + (char) c + "'", start };
        }

        push (Tok::End, "", (int) s.size());
        return out;
    }

    class Parser
    {
    public:
        Parser (std::vector<Token> t, const Library& l) : toks (std::move (t)), lib (l) {}

        NodePtr parseAll()
        {
            if (peek().type == Tok::End)
                throw ParseError { "The formula is empty", 0 };

            auto n = parseOr();

            if (peek().type != Tok::End)
            {
                if (peek().type == Tok::RParen)
                    throw ParseError { "Unmatched ')'", peek().pos };
                throw ParseError { "Unexpected '" + peek().text + "'", peek().pos };
            }

            return n;
        }

    private:
        std::vector<Token> toks;
        const Library& lib;
        size_t p = 0;

        const Token& peek() const { return toks[p]; }
        const Token& next() { return toks[p++]; }

        bool isOp (const char* s) const { return peek().type == Tok::Op && peek().text == s; }

        NodePtr binary (const std::string& sym, NodePtr a, NodePtr b)
        {
            return makeOperator (sym, { std::move (a), std::move (b) });
        }

        NodePtr parseOr()
        {
            auto n = parseAnd();
            while (isOp ("||")) { next(); n = binary ("||", n, parseAnd()); }
            return n;
        }

        NodePtr parseAnd()
        {
            auto n = parseCompare();
            while (isOp ("&&")) { next(); n = binary ("&&", n, parseCompare()); }
            return n;
        }

        NodePtr parseCompare()
        {
            auto n = parseAdd();
            while (isOp ("<") || isOp (">") || isOp ("<=") || isOp (">=") || isOp ("==") || isOp ("!="))
            {
                auto sym = next().text;
                n = binary (sym, n, parseAdd());
            }
            return n;
        }

        NodePtr parseAdd()
        {
            auto n = parseMul();
            while (isOp ("+") || isOp ("-"))
            {
                auto sym = next().text;
                n = binary (sym, n, parseMul());
            }
            return n;
        }

        bool startsPrimary() const
        {
            auto t = peek().type;
            return t == Tok::Number || t == Tok::Ident || t == Tok::LParen || t == Tok::Underscore;
        }

        NodePtr parseMul()
        {
            auto n = parseUnary();

            for (;;)
            {
                if (isOp ("*") || isOp ("/") || isOp ("%"))
                {
                    auto sym = next().text;
                    n = binary (sym, n, parseUnary());
                }
                else if (startsPrimary())
                {
                    n = binary ("*", n, parseUnary()); // implicit multiplication
                }
                else
                {
                    break;
                }
            }

            return n;
        }

        NodePtr parseUnary()
        {
            if (isOp ("-"))
            {
                next();
                auto operand = parseUnary();

                if (operand->kind == NodeKind::Number && ! operand->bypassed)
                {
                    operand->number = -operand->number;
                    return operand;
                }

                return makeOperator ("neg", { operand });
            }

            if (isOp ("+"))
            {
                next();
                return parseUnary();
            }

            if (isOp ("!"))
            {
                next();
                return makeOperator ("!", { parseUnary() });
            }

            if (peek().type == Tok::Tilde)
            {
                next();
                auto operand = parseUnary();
                if (operand->canBypass())
                    operand->bypassed = true;
                return operand;
            }

            return parsePower();
        }

        NodePtr parsePower()
        {
            auto base = parsePrimary();

            if (isOp ("^"))
            {
                next();
                return binary ("^", base, parseUnary()); // right-associative; allows 2^-x
            }

            return base;
        }

        NodePtr parsePrimary()
        {
            const auto& t = peek();

            switch (t.type)
            {
                case Tok::Number:
                {
                    auto v = next().value;
                    return makeNumber (v);
                }

                case Tok::Underscore:
                    next();
                    return makeEmpty();

                case Tok::LParen:
                {
                    const int openPos = t.pos;
                    next();
                    if (peek().type == Tok::RParen)
                        throw ParseError { "Empty parentheses", openPos };

                    auto inner = parseOr();
                    if (peek().type != Tok::RParen)
                        throw ParseError { "Missing ')'", openPos };
                    next();
                    return inner;
                }

                case Tok::Ident:
                    return parseIdentifier();

                case Tok::End:
                    throw ParseError { "The formula ends too early", t.pos };

                default:
                    throw ParseError { "Unexpected '" + t.text + "'", t.pos };
            }
        }

        NodePtr parseIdentifier()
        {
            const auto tok = next();
            const auto& name = tok.text;

            if (auto* f = lib.function (name))
            {
                std::vector<NodePtr> args;

                if (peek().type == Tok::LParen)
                {
                    const int openPos = peek().pos;
                    next();

                    if (peek().type != Tok::RParen)
                    {
                        for (;;)
                        {
                            args.push_back (parseOr());

                            if (peek().type == Tok::Comma)
                            {
                                next();
                                continue;
                            }

                            if (peek().type == Tok::RParen)
                                break;

                            throw ParseError { "Expected ',' or ')' in " + name + "(...)", peek().pos };
                        }
                    }

                    if (peek().type != Tok::RParen)
                        throw ParseError { "Missing ')' for " + name, openPos };
                    next();
                }

                if (args.size() > f->args.size())
                    throw ParseError { name + " takes " + std::to_string (f->args.size()) + " input"
                                           + (f->args.size() == 1 ? "" : "s") + ": " + f->signature(), tok.pos };

                while (args.size() < f->args.size())
                    args.push_back (makeEmpty());

                return makeCall (name, std::move (args));
            }

            if (auto* v = lib.variable (name))
                return makeVariable (v->name); // aliases (x, z) become the variable they stand for

            if (peek().type == Tok::LParen)
                throw ParseError { "Unknown function '" + name + "'", tok.pos };

            return makeParam (name);
        }
    };
} // namespace

ParseResult parseFormula (const std::string& text, const Library& library)
{
    ParseResult result;

    try
    {
        Parser parser (tokenize (text), library);
        result.root = parser.parseAll();
    }
    catch (const ParseError& e)
    {
        result.root = nullptr;
        result.error = e.message;
        result.errorPosition = e.pos;
    }

    return result;
}

ParseResult parseFormula (const std::string& text)
{
    return parseFormula (text, Library::instance());
}

} // namespace fd2
