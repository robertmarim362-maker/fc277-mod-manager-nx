#include "json_parser.hpp"

#include <cerrno>
#include <cmath>
#include <cstdlib>
#include <iomanip>
#include <limits>
#include <sstream>
#include <stdexcept>
#include <utility>

namespace json_parser {

Value::Value() : value_(nullptr) {}
Value::Value(std::nullptr_t) : value_(nullptr) {}
Value::Value(bool value) : value_(value) {}
Value::Value(int value) : value_(static_cast<std::int64_t>(value)) {}
Value::Value(std::int64_t value) : value_(value) {}
Value::Value(double value) : value_(value) {}
Value::Value(const char* value) : value_(std::string(value == nullptr ? "" : value)) {}
Value::Value(const std::string& value) : value_(value) {}
Value::Value(std::string&& value) : value_(std::move(value)) {}
Value::Value(const Array& value) : value_(value) {}
Value::Value(Array&& value) : value_(std::move(value)) {}
Value::Value(const Object& value) : value_(value) {}
Value::Value(Object&& value) : value_(std::move(value)) {}

bool Value::isNull() const { return std::holds_alternative<std::nullptr_t>(value_); }
bool Value::isBoolean() const { return std::holds_alternative<bool>(value_); }
bool Value::isInteger() const { return std::holds_alternative<std::int64_t>(value_); }
bool Value::isNumber() const { return isInteger() || std::holds_alternative<double>(value_); }
bool Value::isString() const { return std::holds_alternative<std::string>(value_); }
bool Value::isArray() const { return std::holds_alternative<Array>(value_); }
bool Value::isObject() const { return std::holds_alternative<Object>(value_); }

bool Value::asBoolean() const { return std::get<bool>(value_); }
std::int64_t Value::asInteger() const { return std::get<std::int64_t>(value_); }

double Value::asNumber() const {
    if (isInteger()) {
        return static_cast<double>(asInteger());
    }
    return std::get<double>(value_);
}

const std::string& Value::asString() const { return std::get<std::string>(value_); }
const Value::Array& Value::asArray() const { return std::get<Array>(value_); }
Value::Array& Value::asArray() { return std::get<Array>(value_); }
const Value::Object& Value::asObject() const { return std::get<Object>(value_); }
Value::Object& Value::asObject() { return std::get<Object>(value_); }

const Value* Value::find(const std::string& key) const {
    if (!isObject()) {
        return nullptr;
    }
    const auto iterator = asObject().find(key);
    return iterator == asObject().end() ? nullptr : &iterator->second;
}

Value* Value::find(const std::string& key) {
    if (!isObject()) {
        return nullptr;
    }
    const auto iterator = asObject().find(key);
    return iterator == asObject().end() ? nullptr : &iterator->second;
}

const Value& Value::at(const std::string& key) const {
    const Value* value = find(key);
    if (value == nullptr) {
        throw std::out_of_range("JSON object has no key: " + key);
    }
    return *value;
}

Value& Value::operator[](const std::string& key) {
    if (!isObject()) {
        value_ = Object{};
    }
    return asObject()[key];
}

namespace {

class Parser {
public:
    explicit Parser(const std::string& input) : input_(input) {}

    Value run() {
        skipWhitespace();
        Value result = parseValue(0);
        skipWhitespace();
        if (position_ != input_.size()) {
            fail("unexpected characters after JSON value");
        }
        return result;
    }

private:
    const std::string& input_;
    std::size_t position_ = 0;

    [[noreturn]] void fail(const std::string& message) const {
        throw std::runtime_error("JSON parse error at byte " +
                                 std::to_string(position_) + ": " + message);
    }

    void skipWhitespace() {
        while (position_ < input_.size()) {
            const char character = input_[position_];
            if (character != ' ' && character != '\t' &&
                character != '\r' && character != '\n') {
                break;
            }
            ++position_;
        }
    }

    bool consume(char expected) {
        if (position_ < input_.size() && input_[position_] == expected) {
            ++position_;
            return true;
        }
        return false;
    }

    void expect(char expected) {
        if (!consume(expected)) {
            fail(std::string("expected '") + expected + "'");
        }
    }

    Value parseValue(unsigned int depth) {
        if (depth > 128) {
            fail("maximum nesting depth exceeded");
        }
        skipWhitespace();
        if (position_ >= input_.size()) {
            fail("unexpected end of input");
        }

        switch (input_[position_]) {
            case 'n':
                parseLiteral("null");
                return Value();
            case 't':
                parseLiteral("true");
                return Value(true);
            case 'f':
                parseLiteral("false");
                return Value(false);
            case '"':
                return Value(parseString());
            case '[':
                return parseArray(depth + 1);
            case '{':
                return parseObject(depth + 1);
            default:
                if (input_[position_] == '-' ||
                    (input_[position_] >= '0' && input_[position_] <= '9')) {
                    return parseNumber();
                }
                fail("invalid value");
        }
    }

    void parseLiteral(const char* literal) {
        while (*literal != '\0') {
            if (position_ >= input_.size() || input_[position_] != *literal) {
                fail("invalid literal");
            }
            ++position_;
            ++literal;
        }
    }

    static void appendUtf8(std::string& output, std::uint32_t codepoint) {
        if (codepoint <= 0x7f) {
            output.push_back(static_cast<char>(codepoint));
        } else if (codepoint <= 0x7ff) {
            output.push_back(static_cast<char>(0xc0 | (codepoint >> 6)));
            output.push_back(static_cast<char>(0x80 | (codepoint & 0x3f)));
        } else if (codepoint <= 0xffff) {
            output.push_back(static_cast<char>(0xe0 | (codepoint >> 12)));
            output.push_back(static_cast<char>(0x80 | ((codepoint >> 6) & 0x3f)));
            output.push_back(static_cast<char>(0x80 | (codepoint & 0x3f)));
        } else {
            output.push_back(static_cast<char>(0xf0 | (codepoint >> 18)));
            output.push_back(static_cast<char>(0x80 | ((codepoint >> 12) & 0x3f)));
            output.push_back(static_cast<char>(0x80 | ((codepoint >> 6) & 0x3f)));
            output.push_back(static_cast<char>(0x80 | (codepoint & 0x3f)));
        }
    }

    std::uint32_t parseHexQuad() {
        if (input_.size() - position_ < 4) {
            fail("incomplete unicode escape");
        }
        std::uint32_t result = 0;
        for (unsigned int index = 0; index < 4; ++index) {
            const char character = input_[position_++];
            result <<= 4;
            if (character >= '0' && character <= '9') {
                result |= static_cast<std::uint32_t>(character - '0');
            } else if (character >= 'a' && character <= 'f') {
                result |= static_cast<std::uint32_t>(character - 'a' + 10);
            } else if (character >= 'A' && character <= 'F') {
                result |= static_cast<std::uint32_t>(character - 'A' + 10);
            } else {
                fail("invalid unicode escape");
            }
        }
        return result;
    }

    std::string parseString() {
        expect('"');
        std::string result;
        while (position_ < input_.size()) {
            const unsigned char character =
                static_cast<unsigned char>(input_[position_++]);
            if (character == '"') {
                return result;
            }
            if (character < 0x20) {
                fail("unescaped control character in string");
            }
            if (character != '\\') {
                result.push_back(static_cast<char>(character));
                continue;
            }
            if (position_ >= input_.size()) {
                fail("incomplete string escape");
            }
            const char escaped = input_[position_++];
            switch (escaped) {
                case '"': result.push_back('"'); break;
                case '\\': result.push_back('\\'); break;
                case '/': result.push_back('/'); break;
                case 'b': result.push_back('\b'); break;
                case 'f': result.push_back('\f'); break;
                case 'n': result.push_back('\n'); break;
                case 'r': result.push_back('\r'); break;
                case 't': result.push_back('\t'); break;
                case 'u': {
                    std::uint32_t codepoint = parseHexQuad();
                    if (codepoint >= 0xd800 && codepoint <= 0xdbff) {
                        if (input_.size() - position_ < 6 ||
                            input_[position_] != '\\' ||
                            input_[position_ + 1] != 'u') {
                            fail("missing low surrogate");
                        }
                        position_ += 2;
                        const std::uint32_t low = parseHexQuad();
                        if (low < 0xdc00 || low > 0xdfff) {
                            fail("invalid low surrogate");
                        }
                        codepoint = 0x10000 + ((codepoint - 0xd800) << 10) +
                                    (low - 0xdc00);
                    } else if (codepoint >= 0xdc00 && codepoint <= 0xdfff) {
                        fail("unexpected low surrogate");
                    }
                    appendUtf8(result, codepoint);
                    break;
                }
                default:
                    fail("invalid string escape");
            }
        }
        fail("unterminated string");
    }

    Value parseArray(unsigned int depth) {
        expect('[');
        skipWhitespace();
        Value::Array result;
        if (consume(']')) {
            return Value(std::move(result));
        }
        while (true) {
            result.push_back(parseValue(depth));
            skipWhitespace();
            if (consume(']')) {
                return Value(std::move(result));
            }
            expect(',');
            skipWhitespace();
        }
    }

    Value parseObject(unsigned int depth) {
        expect('{');
        skipWhitespace();
        Value::Object result;
        if (consume('}')) {
            return Value(std::move(result));
        }
        while (true) {
            if (position_ >= input_.size() || input_[position_] != '"') {
                fail("object key must be a string");
            }
            std::string key = parseString();
            skipWhitespace();
            expect(':');
            result[std::move(key)] = parseValue(depth);
            skipWhitespace();
            if (consume('}')) {
                return Value(std::move(result));
            }
            expect(',');
            skipWhitespace();
        }
    }

    Value parseNumber() {
        const std::size_t start = position_;
        consume('-');
        if (consume('0')) {
            if (position_ < input_.size() &&
                input_[position_] >= '0' && input_[position_] <= '9') {
                fail("leading zero in number");
            }
        } else {
            if (position_ >= input_.size() ||
                input_[position_] < '1' || input_[position_] > '9') {
                fail("invalid number");
            }
            while (position_ < input_.size() &&
                   input_[position_] >= '0' && input_[position_] <= '9') {
                ++position_;
            }
        }

        bool integer = true;
        if (consume('.')) {
            integer = false;
            const std::size_t fractionStart = position_;
            while (position_ < input_.size() &&
                   input_[position_] >= '0' && input_[position_] <= '9') {
                ++position_;
            }
            if (fractionStart == position_) {
                fail("fraction requires at least one digit");
            }
        }
        if (position_ < input_.size() &&
            (input_[position_] == 'e' || input_[position_] == 'E')) {
            integer = false;
            ++position_;
            if (position_ < input_.size() &&
                (input_[position_] == '+' || input_[position_] == '-')) {
                ++position_;
            }
            const std::size_t exponentStart = position_;
            while (position_ < input_.size() &&
                   input_[position_] >= '0' && input_[position_] <= '9') {
                ++position_;
            }
            if (exponentStart == position_) {
                fail("exponent requires at least one digit");
            }
        }

        const std::string number = input_.substr(start, position_ - start);
        if (integer) {
            errno = 0;
            char* end = nullptr;
            const long long parsed = std::strtoll(number.c_str(), &end, 10);
            if (errno == 0 && end != number.c_str() && *end == '\0') {
                return Value(static_cast<std::int64_t>(parsed));
            }
        }

        errno = 0;
        char* end = nullptr;
        const double parsed = std::strtod(number.c_str(), &end);
        if (errno == ERANGE || end == number.c_str() || *end != '\0' ||
            !std::isfinite(parsed)) {
            fail("number is outside the supported range");
        }
        return Value(parsed);
    }
};

void appendEscapedString(std::ostringstream& output, const std::string& value) {
    static const char* hex = "0123456789abcdef";
    output.put('"');
    for (unsigned char character : value) {
        switch (character) {
            case '"': output << "\\\""; break;
            case '\\': output << "\\\\"; break;
            case '\b': output << "\\b"; break;
            case '\f': output << "\\f"; break;
            case '\n': output << "\\n"; break;
            case '\r': output << "\\r"; break;
            case '\t': output << "\\t"; break;
            default:
                if (character < 0x20) {
                    output << "\\u00" << hex[character >> 4] << hex[character & 0x0f];
                } else {
                    output.put(static_cast<char>(character));
                }
        }
    }
    output.put('"');
}

void appendIndent(std::ostringstream& output, unsigned int width, unsigned int depth) {
    if (width != 0) {
        output.put('\n');
        for (unsigned int index = 0; index < width * depth; ++index) {
            output.put(' ');
        }
    }
}

void appendValue(std::ostringstream& output, const Value& value,
                 unsigned int width, unsigned int depth) {
    if (value.isNull()) {
        output << "null";
    } else if (value.isBoolean()) {
        output << (value.asBoolean() ? "true" : "false");
    } else if (value.isInteger()) {
        output << value.asInteger();
    } else if (value.isNumber()) {
        const double number = value.asNumber();
        if (!std::isfinite(number)) {
            throw std::runtime_error("cannot serialize a non-finite JSON number");
        }
        std::ostringstream numberOutput;
        numberOutput << std::setprecision(std::numeric_limits<double>::max_digits10)
                     << number;
        output << numberOutput.str();
    } else if (value.isString()) {
        appendEscapedString(output, value.asString());
    } else if (value.isArray()) {
        output.put('[');
        const Value::Array& array = value.asArray();
        for (std::size_t index = 0; index < array.size(); ++index) {
            if (index != 0) {
                output.put(',');
            }
            if (width != 0) {
                appendIndent(output, width, depth + 1);
            }
            appendValue(output, array[index], width, depth + 1);
        }
        if (!array.empty() && width != 0) {
            appendIndent(output, width, depth);
        }
        output.put(']');
    } else {
        output.put('{');
        const Value::Object& object = value.asObject();
        std::size_t index = 0;
        for (const auto& member : object) {
            if (index++ != 0) {
                output.put(',');
            }
            if (width != 0) {
                appendIndent(output, width, depth + 1);
            }
            appendEscapedString(output, member.first);
            output << (width == 0 ? ":" : ": ");
            appendValue(output, member.second, width, depth + 1);
        }
        if (!object.empty() && width != 0) {
            appendIndent(output, width, depth);
        }
        output.put('}');
    }
}

}  // namespace

Value parse(const std::string& input) {
    return Parser(input).run();
}

std::string stringify(const Value& value, unsigned int indentWidth) {
    std::ostringstream output;
    appendValue(output, value, indentWidth, 0);
    return output.str();
}

}  // namespace json_parser
