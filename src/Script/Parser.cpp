#include "Internal.hpp"
#include <algorithm>
#include <sstream>
#include <cctype>
namespace Dov::Script {
namespace {
struct LogicalLine {
    int line = 0, indent = 0;
    std::vector<std::string> tokens;
};
bool alpha(char c) {
    return std::isalpha(static_cast<unsigned char>(c)) || c == '_';
}
bool digit(char c) {
    return c >= '0' && c <= '9';
}
std::vector<LogicalLine> tokenize(std::string_view input) {
    if (input.size() > 65536)
        throw Diagnostic(1, "Script exceeds 64 KiB");
    if (input.starts_with("\xEF\xBB\xBF"))
        input.remove_prefix(3);
    std::istringstream stream{std::string(input)};
    std::vector<LogicalLine> result;
    std::string s;
    int line = 0, depth = 0;
    LogicalLine current;
    while (std::getline(stream, s)) {
        ++line;
        if (!s.empty() && s.back() == '\r')
            s.pop_back();
        size_t p = 0;
        int indent = 0;
        while (p < s.size() && (s[p] == ' ' || s[p] == '\t'))
            indent += s[p++] == '\t' ? 4 : 1;
        if (!depth)
            current = {line, indent, {}};
        while (p < s.size()) {
            char c = s[p];
            if (c == ' ' || c == '\t') {
                ++p;
                continue;
            }
            if (c == '#' || s.compare(p, 2, "//") == 0)
                break;
            size_t start = p++;
            if (alpha(c)) {
                while (p < s.size() && (alpha(s[p]) || digit(s[p]) || s[p] == '.'))
                    p++;
            } else if (digit(c) || (c == '.' && p < s.size() && digit(s[p]))) {
                while (p < s.size() && (digit(s[p]) || s[p] == '.'))
                    p++;
            } else if (c == '"' || c == '\'') {
                while (p < s.size() && s[p] != c)
                    p++;
                if (p == s.size())
                    throw Diagnostic(line, "Unclosed string");
                p++;
            } else if (c == '(') {
                if (++depth > 48)
                    throw Diagnostic(line, "Too many nested parentheses");
            } else if (c == ')') {
                if (--depth < 0)
                    throw Diagnostic(line, "Unexpected )");
            } else if (std::string_view("+-*/!=<>").find(c) != std::string_view::npos) {
                if (p < s.size() && s[p] == '=')
                    p++;
            } else if (c != ':' && c != ',')
                throw Diagnostic(line, "Unexpected character");
            current.tokens.push_back(s.substr(start, p - start));
            if (current.tokens.size() > 400)
                throw Diagnostic(line, "Expression too long");
        }
        if (!depth && !current.tokens.empty())
            result.push_back(std::move(current));
    }
    if (depth)
        throw Diagnostic(current.line, "Unclosed parentheses");
    if (result.empty())
        throw Diagnostic(1, "Add a Behaviour class");
    return result;
}
} // namespace
std::vector<Statement> parse(std::string_view text) {
    auto lines = tokenize(text);
    size_t pos = 0;
    auto readBlock = [&](auto &&self, int indent, int depth) -> std::vector<Statement> {
        std::vector<Statement> list;
        while (pos < lines.size() && lines[pos].indent >= indent) {
            auto &line = lines[pos++];
            if (depth > 32 || line.indent != indent)
                throw Diagnostic(line.line, "Unexpected indentation");
            Statement st{line.line, std::move(line.tokens), {}};
            if (st.tokens.back() == ":") {
                if (pos == lines.size() || lines[pos].indent <= indent)
                    throw Diagnostic(st.line, "Expected an indented block");
                st.body = self(self, lines[pos].indent, depth + 1);
            }
            list.push_back(std::move(st));
        }
        return list;
    };
    return readBlock(readBlock, 0, 0);
}
} // namespace Dov::Script
