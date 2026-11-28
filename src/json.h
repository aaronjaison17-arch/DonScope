#pragma once
#include <string>
#include <vector>
#include <map>

namespace json {

enum class Type { Null, Bool, Number, String, Array, Object };

struct Value {
    Type type = Type::Null;
    bool b = false;
    double num = 0.0;
    std::string str;
    std::vector<Value> arr;
    std::map<std::string, Value> obj;

    Value() = default;

    static Value makeBool(bool v) { Value x; x.type = Type::Bool; x.b = v; return x; }
    static Value makeNum(double v) { Value x; x.type = Type::Number; x.num = v; return x; }
    static Value makeString(const std::string& s) { Value x; x.type = Type::String; x.str = s; return x; }
    static Value makeArray() { Value x; x.type = Type::Array; return x; }
    static Value makeObject() { Value x; x.type = Type::Object; return x; }

    bool isObject() const { return type == Type::Object; }
    bool isArray()  const { return type == Type::Array; }

    Value* find(const std::string& key) {
        if (type != Type::Object) return nullptr;
        auto it = obj.find(key);
        return it == obj.end() ? nullptr : &it->second;
    }
    const Value* find(const std::string& key) const {
        if (type != Type::Object) return nullptr;
        auto it = obj.find(key);
        return it == obj.end() ? nullptr : &it->second;
    }
    Value& operator[](const std::string& key) {
        if (type != Type::Object) { type = Type::Object; }
        return obj[key];
    }

    bool asBool(bool def = false) const { return type == Type::Bool ? b : def; }
    double asNum(double def = 0.0) const { return type == Type::Number ? num : def; }
    std::string asStr(const std::string& def = std::string()) const { return type == Type::String ? str : def; }
};

// Returns false on parse error; fills err if provided.
bool parse(const std::string& text, Value& out, std::string* err = nullptr);

// indent < 0 => compact. indent >= 0 => pretty with that many spaces.
std::string dump(const Value& v, int indent = -1);

} // namespace json