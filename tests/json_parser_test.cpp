#include "json_parser.hpp"

#include <cassert>
#include <iostream>
#include <stdexcept>

int main() {
    const std::string input =
        "{\"text\":\"quote: \\\" line\\n snowman \\u2603 rocket "
        "\\ud83d\\ude80\",\"nested\":[1,-2,3.5,true,false,null,{\"k\":\"v\"}]}";
    const json_parser::Value parsed = json_parser::parse(input);
    assert(parsed.isObject());
    assert(parsed.at("text").isString());
    assert(parsed.at("text").asString().find("quote: \"") != std::string::npos);
    assert(parsed.at("text").asString().find('\n') != std::string::npos);
    assert(parsed.at("text").asString().find("\xe2\x98\x83") != std::string::npos);
    assert(parsed.at("text").asString().find("\xf0\x9f\x9a\x80") != std::string::npos);

    const json_parser::Value& values = parsed.at("nested");
    assert(values.isArray());
    assert(values.asArray().size() == 7);
    assert(values.asArray()[0].isInteger());
    assert(values.asArray()[0].asInteger() == 1);
    assert(values.asArray()[1].asInteger() == -2);
    assert(values.asArray()[2].isNumber());
    assert(values.asArray()[2].asNumber() == 3.5);
    assert(values.asArray()[3].asBoolean());
    assert(!values.asArray()[4].asBoolean());
    assert(values.asArray()[5].isNull());
    assert(values.asArray()[6].at("k").asString() == "v");

    const json_parser::Value roundTrip =
        json_parser::parse(json_parser::stringify(parsed, 2));
    assert(roundTrip.at("nested").asArray().size() == 7);
    assert(roundTrip.at("text").asString() == parsed.at("text").asString());

    bool rejectedInvalidJson = false;
    try {
        json_parser::parse("{\"missing\": [1,}");
    } catch (const std::runtime_error&) {
        rejectedInvalidJson = true;
    }
    assert(rejectedInvalidJson);
    std::cout << "JSON parser tests passed\n";
}
