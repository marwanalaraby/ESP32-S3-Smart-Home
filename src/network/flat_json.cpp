#include "flat_json.h"
#include <cstring>
namespace dashboard {
bool equal(const char* a, const char* b) { return a && std::strcmp(a, b) == 0; }
bool white(char c) { return c == ' ' || c == '\t' || c == '\r' || c == '\n'; }
bool alpha(char c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
                            (c >= '0' && c <= '9') || c == '_'; }
bool digit(char c) { return c >= '0' && c <= '9'; }

// Restrict the wire grammar before the library parser: one flat JSON object of
// ASCII identifiers, integer values and booleans. Reject duplicate/escaped keys,
// trailing input, relaxed JSON, nesting and numeric coercion. No general JSON
// parser or string-unescaping implementation is introduced here.
bool strictFlatJson(const char* s, std::size_t n) {
    if (!s || n==0 || n>256) return false;
    std::size_t i = 0, keys = 0;
    char names[20][33] = {};
    auto space = [&]() { while (i < n && white(s[i])) ++i; };
    auto identifier = [&](char* destination) {
        if (i >= n || s[i++] != '"') return false;
        std::size_t length = 0;
        while (i < n && alpha(s[i]) && length < 32) {
            if (destination) destination[length] = s[i];
            ++length; ++i;
        }
        if (i >= n || s[i++] != '"') return false;
        if (destination) destination[length] = '\0';
        return length > 0;
    };
    space();
    if (i >= n || s[i++] != '{') return false;
    space();
    if (i < n && s[i] == '}') { ++i; space(); return i == n; }
    for (;;) {
        if (keys >= 20 || !identifier(names[keys])) return false;
        for (std::size_t k = 0; k < keys; ++k)
            if (equal(names[k], names[keys])) return false;
        ++keys; space();
        if (i >= n || s[i++] != ':') return false;
        space();
        if (i < n && s[i] == '"') {
            if (!identifier(nullptr)) return false;
        } else if (i + 4 <= n && std::memcmp(s + i, "true", 4) == 0) i += 4;
        else if (i + 5 <= n && std::memcmp(s + i, "false", 5) == 0) i += 5;
        else {
            if (i < n && s[i] == '-') ++i;
            if (i >= n || !digit(s[i])) return false;
            if (s[i] == '0') ++i;
            else while (i < n && digit(s[i])) ++i;
        }
        space();
        if (i >= n) return false;
        if (s[i] == '}') { ++i; space(); return i == n; }
        if (s[i++] != ',') return false;
        space();
    }
}
}
