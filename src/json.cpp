#include "json.h"
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <sstream>

namespace json {

namespace {

struct Parser {
    const std::string& s;
    size_t i = 0;
    std::string err;

    explicit Parser(const std::string& text) : s(text) {}

    void skipWs() {
        while (i < s.size()) {
            char c = s[i];
            if (c == ' ' || c == '\t' || c == '\n' || c == '\r') i++;
            else break;
        }
    }

    bool fail(const std::string& m) { if (err.empty()) err = m; return false; }

    static void appendUtf8(std::string& out, unsigned int cp) {
        if (cp <= 0x7F) {
            out.push_back((char)cp);
        } else if (cp <= 0x7FF) {
            out.push_back((char)(0xC0 | (cp >> 6)));
            out.push_back((char)(0x80 | (cp & 0x3F)));
        } else if (cp <= 0xFFFF) {
            out.push_back((char)(0xE0 | (cp >> 12)));
            out.push_back((char)(0x80 | ((cp >> 6) & 0x3F)));
            out.push_back((char)(0x80 | (cp & 0x3F)));
        } else {
            out.push_back((char)(0xF0 | (cp >> 18)));
            out.push_back((char)(0x80 | ((cp >> 12) & 0x3F)));
            out.push_back((char)(0x80 | ((cp >> 6) & 0x3F)));
            out.push_back((char)(0x80 | (cp & 0x3F)));
        }
    }

    bool parseHex4(unsigned int& v) {
        if (i + 4 > s.size()) return fail("bad \\u escape");
        v = 0;
        for (int k = 0; k < 4; ++k) {
            char c = s[i++];
            v <<= 4;
            if (c >= '0' && c <= '9') v |= (c - '0');
            else if (c >= 'a' && c <= 'f') v |= (c - 'a' + 10);
            else if (c >= 'A' && c <= 'F') v |= (c - 'A' + 10);
            else return fail("bad hex in \\u");
        }
        return true;
    }

    bool parseString(std::string& out) {
        if (i >= s.size() || s[i] != '"') return fail("expected string");
        i++;
        out.clear();
        while (i < s.size()) {
            char c = s[i++];
            if (c == '"') return true;
            if (c == '\\') {
                if (i >= s.size()) return fail("bad escape");
                char e = s[i++];
                switch (e) {
                    case '"': out.push_back('"'); break;
                    case '\\': out.push_back('\\'); break;
                    case '/': out.push_back('/'); break;
                    case 'b': out.push_back('\b'); break;
                    case 'f': out.push_back('\f'); break;
                    case 'n': out.push_back('\n'); break;
                    case 'r': out.push_back('\r'); break;
                    case 't': out.push_back('\t'); break;
                    case 'u': {
                        unsigned int cp;
                        if (!parseHex4(cp)) return false;
                        if (cp >= 0xD800 && cp <= 0xDBFF) {
                            if (i + 1 < s.size() && s[i] == '\\' && s[i+1] == 'u') {
                                i += 2;
                                unsigned int lo;
                                if (!parseHex4(lo)) return false;
                                cp = 0x10000 + ((cp - 0xD800) << 10) + (lo - 0xDC00);
                            }
                        }
                        appendUtf8(out, cp);
                        break;
                    }
                    default: return fail("bad escape char");
                }
            } else {
                out.push_back(c);
            }
        }
        return fail("unterminated string");
    }

    bool parseNumber(Value& v) {
        size_t start = i;
        if (i < s.size() && (s[i] == '-' || s[i] == '+')) i++;
        bool any = false;
        while (i < s.size() && std::isdigit((unsigned char)s[i])) { i++; any = true; }
        if (i < s.size() && s[i] == '.') { i++; while (i < s.size() && std::isdigit((unsigned char)s[i])) { i++; any = true; } }
        if (i < s.size() && (s[i] == 'e' || s[i] == 'E')) {
            i++;
            if (i < s.size() && (s[i] == '-' || s[i] == '+')) i++;
            while (i < s.size() && std::isdigit((unsigned char)s[i])) { i++; any = true; }
        }
        if (!any) return fail("bad number");
        std::string tok = s.substr(start, i - start);
        v.type = Type::Number;
        v.num = std::strtod(tok.c_str(), nullptr);
        return true;
    }

    bool parseValue(Value& v) {
        skipWs();
        if (i >= s.size()) return fail("unexpected end");
        char c = s[i];
        if (c == '{') return parseObject(v);
        if (c == '[') return parseArray(v);
        if (c == '"') { v.type = Type::String; return parseString(v.str); }
        if (c == 't' || c == 'f') {
            if (s.compare(i, 4, "true") == 0) { i += 4; v.type = Type::Bool; v.b = true; return true; }
            if (s.compare(i, 5, "false") == 0) { i += 5; v.type = Type::Bool; v.b = false; return true; }
            return fail("bad literal");
        }
        if (c == 'n') {
            if (s.compare(i, 4, "null") == 0) { i += 4; v.type = Type::Null; return true; }
            return fail("bad literal");
        }
        return parseNumber(v);
    }

    bool parseArray(Value& v) {
        v.type = Type::Array;
        i++; // [
        skipWs();
        if (i < s.size() && s[i] == ']') { i++; return true; }
        while (true) {
            Value elem;
            if (!parseValue(elem)) return false;
            v.arr.push_back(std::move(elem));
            skipWs();
            if (i >= s.size()) return fail("unterminated array");
            if (s[i] == ',') { i++; continue; }
            if (s[i] == ']') { i++; return true; }
            return fail("expected , or ]");
        }
    }

    bool parseObject(Value& v) {
        v.type = Type::Object;
        i++; // {
        skipWs();
        if (i < s.size() && s[i] == '}') { i++; return true; }
        while (true) {
            skipWs();
            std::string key;
            if (!parseString(key)) return false;
            skipWs();
            if (i >= s.size() || s[i] != ':') return fail("expected :");
            i++;
            Value val;
            if (!parseValue(val)) return false;
            v.obj[key] = std::move(val);
            skipWs();
            if (i >= s.size()) return fail("unterminated object");
            if (s[i] == ',') { i++; continue; }
            if (s[i] == '}') { i++; return true; }
            return fail("expected , or }");
        }
    }
};

void dumpTo(const Value& v, std::string& out, int indent, int depth) {
    auto pad = [&](int d) { if (indent >= 0) out.append((size_t)(indent * d), ' '); };
    switch (v.type) {
        case Type::Null: out += "null"; break;
        case Type::Bool: out += v.b ? "true" : "false"; break;
        case Type::Number: {
            char buf[64];
            if (std::isfinite(v.num) && v.num == std::floor(v.num) && std::fabs(v.num) < 1e15) {
                std::snprintf(buf, sizeof(buf), "%lld", (long long)v.num);
            } else {
                std::snprintf(buf, sizeof(buf), "%.9g", v.num);
            }
            out += buf;
            break;
        }
        case Type::String: {
            out.push_back('"');
            for (char c : v.str) {
                switch (c) {
                    case '"': out += "\\\""; break;
                    case '\\': out += "\\\\"; break;
                    case '\b': out += "\\b"; break;
                    case '\f': out += "\\f"; break;
                    case '\n': out += "\\n"; break;
                    case '\r': out += "\\r"; break;
                    case '\t': out += "\\t"; break;
                    default:
                        if ((unsigned char)c < 0x20) {
                            char b2[8]; std::snprintf(b2, sizeof(b2), "\\u%04x", (unsigned char)c); out += b2;
                        } else out.push_back(c);
                }
            }
            out.push_back('"');
            break;
        }
        case Type::Array: {
            if (v.arr.empty()) { out += "[]"; break; }
            out.push_back('[');
            for (size_t k = 0; k < v.arr.size(); ++k) {
                if (k) out.push_back(',');
                if (indent >= 0) { out.push_back('\n'); pad(depth + 1); }
                dumpTo(v.arr[k], out, indent, depth + 1);
            }
            if (indent >= 0) { out.push_back('\n'); pad(depth); }
            out.push_back(']');
            break;
        }
        case Type::Object: {
            if (v.obj.empty()) { out += "{}"; break; }
            out.push_back('{');
            bool first = true;
            for (const auto& kv : v.obj) {
                if (!first) out.push_back(',');
                first = false;
                if (indent >= 0) { out.push_back('\n'); pad(depth + 1); }
                out.push_back('"');
                for (char c : kv.first) {
                    if (c == '"' || c == '\\') { out.push_back('\\'); out.push_back(c); }
                    else out.push_back(c);
                }
                out += "\":";
                if (indent >= 0) out.push_back(' ');
                dumpTo(kv.second, out, indent, depth + 1);
            }
            if (indent >= 0) { out.push_back('\n'); pad(depth); }
            out.push_back('}');
            break;
        }
    }
}

} // namespace

bool parse(const std::string& text, Value& out, std::string* err) {
    Parser p(text);
    Value v;
    if (!p.parseValue(v)) { if (err) *err = p.err; return false; }
    p.skipWs();
    if (p.i != text.size()) { if (err) *err = "trailing data"; return false; }
    out = std::move(v);
    return true;
}

std::string dump(const Value& v, int indent) {
    std::string out;
    dumpTo(v, out, indent, 0);
    return out;
}

} // namespace json