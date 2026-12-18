#include "survival_core/json.hpp"
#include "utf8.hpp"

#include <charconv>
#include <cmath>
#include <type_traits>

namespace survival_core::json {

const Value& Value::at(std::string_view key) const {
    const auto& obj = as<Object>();
    auto it = obj.find(key);
    if (it == obj.end()) throw Error("missing field");
    return it->second;
}

double Value::number() const {
    if (auto n = std::get_if<std::uint64_t>(&data)) return static_cast<double>(*n);
    if (auto n = std::get_if<std::int64_t>(&data)) return static_cast<double>(*n);
    return as<double>();
}

namespace {

void require(bool ok) {
    if (!ok) throw Error("invalid JSON encoding or range");
}

void append_utf8(std::string& s, unsigned cp) {
    if (cp < 128) {
        s += static_cast<char>(cp);
        return;
    }
    const int count = cp < 0x800 ? 1 : cp < 0x10000 ? 2 : 3;
    const unsigned lead = count == 1 ? 0xc0 : count == 2 ? 0xe0 : 0xf0;
    s += static_cast<char>(lead | (cp >> (6 * count)));
    for (int i = count - 1; i >= 0; --i)
        s += static_cast<char>(0x80 | ((cp >> (6 * i)) & 63));
}

class Parser {
    std::string_view s;
    std::size_t pos{};

    char peek() const { return pos < s.size() ? s[pos] : '\0'; }
    char get() {
        require(pos < s.size());
        return s[pos++];
    }
    bool take(char c) {
        if (peek() != c) return false;
        ++pos;
        return true;
    }
    void space() {
        while (take(' ') || take('\t') || take('\r') || take('\n')) {}
    }
    unsigned hex4() {
        unsigned n = 0;
        for (int i = 0; i < 4; ++i) {
            const char c = get();
            n <<= 4;
            if (c >= '0' && c <= '9') n += c - '0';
            else if (c >= 'a' && c <= 'f') n += c - 'a' + 10;
            else if (c >= 'A' && c <= 'F') n += c - 'A' + 10;
            else throw Error("bad unicode escape");
        }
        return n;
    }
    std::string string() {
        require(take('"'));
        std::string out;
        while (!take('"')) {
            char c = get();
            require(static_cast<unsigned char>(c) >= 32);
            if (c != '\\') {
                out += c;
                continue;
            }
            switch (c = get()) {
            case '"': case '\\': case '/': out += c; break;
            case 'b': out += '\b'; break;
            case 'f': out += '\f'; break;
            case 'n': out += '\n'; break;
            case 'r': out += '\r'; break;
            case 't': out += '\t'; break;
            case 'u': {
                unsigned cp = hex4();
                if (cp >= 0xd800 && cp <= 0xdbff) {
                    require(take('\\') && take('u'));
                    unsigned low = hex4();
                    require(low >= 0xdc00 && low <= 0xdfff);
                    cp = 0x10000 + (cp - 0xd800) * 1024 + (low - 0xdc00);
                } else require(cp < 0xdc00 || cp > 0xdfff);
                append_utf8(out, cp);
                break;
            }
            default: throw Error("bad escape");
            }
        }
        require(valid_utf8(out));
        return out;
    }
    bool digit() const { return peek() >= '0' && peek() <= '9'; }
    void digits() {
        require(digit());
        while (digit()) ++pos;
    }
    template<class T> Value convert(std::size_t start) {
        T n{};
        auto end = s.data() + pos;
        auto [p, ec] = std::from_chars(s.data() + start, end, n);
        require(ec == std::errc{} && p == end);
        return n;
    }
    Value number() {
        auto start = pos;
        bool neg = take('-');
        if (!take('0')) digits();
        bool real = take('.');
        if (real) digits();
        if (take('e') || take('E')) {
            real = true;
            if (!take('-')) take('+');
            digits();
        }
        if (real) return convert<double>(start);
        if (neg) return convert<std::int64_t>(start);
        return convert<std::uint64_t>(start);
    }
    Value value(unsigned depth) {
        require(depth <= 128);
        space();
        if (take('{')) {
            Object o;
            space();
            if (!take('}')) {
                do {
                    space();
                    auto key = string();
                    space();
                    require(take(':'));
                    require(o.emplace(std::move(key), value(depth + 1)).second);
                    space();
                } while (take(','));
                require(take('}'));
            }
            return o;
        }
        if (take('[')) {
            Array a;
            space();
            if (!take(']')) {
                do {
                    a.push_back(value(depth + 1));
                    space();
                } while (take(','));
                require(take(']'));
            }
            return a;
        }
        if (peek() == '"') return string();
        if (s.substr(pos, 4) == "null") { pos += 4; return nullptr; }
        if (s.substr(pos, 4) == "true") { pos += 4; return true; }
        if (s.substr(pos, 5) == "false") { pos += 5; return false; }
        return number();
    }
public:
    explicit Parser(std::string_view text) : s(text) {}
    Value read() {
        auto result = value(0);
        space();
        require(pos == s.size());
        return result;
    }
};

void quote(std::string& out, std::string_view s) {
    require(valid_utf8(s));
    constexpr char hex[] = "0123456789abcdef";
    out += '"';
    for (unsigned char c : s) {
        switch (c) {
        case '"': out += "\\\""; break;
        case '\\': out += "\\\\"; break;
        case '\b': out += "\\b"; break;
        case '\f': out += "\\f"; break;
        case '\n': out += "\\n"; break;
        case '\r': out += "\\r"; break;
        case '\t': out += "\\t"; break;
        default:
            if (c < 32) {
                out += "\\u00";
                out += hex[c >> 4];
                out += hex[c & 15];
            } else out += static_cast<char>(c);
        }
    }
    out += '"';
}

void write(std::string& out, const Value& value, unsigned depth) {
    require(depth <= 128);
    std::visit([&]<class T>(const T& v) {
        if constexpr (std::is_same_v<T, std::nullptr_t>) out += "null";
        else if constexpr (std::is_same_v<T, bool>) out += v ? "true" : "false";
        else if constexpr (std::is_same_v<T, std::string>) quote(out, v);
        else if constexpr (std::is_same_v<T, Array> || std::is_same_v<T, Object>) {
            constexpr bool object = std::is_same_v<T, Object>;
            out += object ? '{' : '[';
            bool first = true;
            for (const auto& entry : v) {
                if (!first) out += ',';
                first = false;
                if constexpr (object) {
                    quote(out, entry.first);
                    out += ':';
                    write(out, entry.second, depth + 1);
                } else write(out, entry, depth + 1);
            }
            out += object ? '}' : ']';
        } else {
            char buf[64];
            if constexpr (std::is_same_v<T, double>) require(std::isfinite(v));
            auto [p, ec] = std::to_chars(buf, buf + sizeof buf, v);
            require(ec == std::errc{});
            const std::string_view token(buf, static_cast<std::size_t>(p - buf));
            out += token;
            if constexpr (std::is_same_v<T, double>)
                if (token.find_first_of(".eE") == token.npos) out += ".0";
        }
    }, value.data);
}
} // namespace

Value parse(std::string_view text) { return Parser(text).read(); }

std::string serialize(const Value& value) {
    std::string out;
    write(out, value, 0);
    return out;
}

} // namespace survival_core::json
