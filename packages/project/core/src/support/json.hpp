#pragma once
// box::json —— M0 内置极简 JSON（解析 + 序列化，支持 \uXXXX 与代理对）。
// M1 评估替换为 yyjson；接口语义保持不变，模块侧只依赖 box::json::Value。

#include <cstdint>
#include <string>
#include <utility>
#include <vector>

namespace box::json {

class Value {
public:
    enum class Type { Null, Bool, Number, String, Array, Object };
    using Array  = std::vector<Value>;
    using Member = std::pair<std::string, Value>;
    using Object = std::vector<Member>; // 保序

    Value() = default;
    Value(std::nullptr_t) {}
    Value(bool v)        : type_(Type::Bool), bool_(v) {}
    Value(double v)      : type_(Type::Number), num_(v) {}
    Value(int v)         : type_(Type::Number), num_(double(v)) {}
    Value(int64_t v)     : type_(Type::Number), num_(double(v)) {}
    Value(const char* v) : type_(Type::String), str_(v ? v : "") {}
    Value(std::string v) : type_(Type::String), str_(std::move(v)) {}

    static Value array()  { return Value(Type::Array); }
    static Value object() { return Value(Type::Object); }

    Type type() const { return type_; }
    bool is_null()   const { return type_ == Type::Null; }
    bool is_bool()   const { return type_ == Type::Bool; }
    bool is_number() const { return type_ == Type::Number; }
    bool is_string() const { return type_ == Type::String; }
    bool is_array()  const { return type_ == Type::Array; }
    bool is_object() const { return type_ == Type::Object; }

    bool   as_bool(bool def = false) const { return is_bool() ? bool_ : def; }
    double as_number(double def = 0) const { return is_number() ? num_ : def; }
    const std::string& as_string() const   { return str_; }

    /* object 操作 */
    const Value* find(const std::string& key) const;
    Value&       set(std::string key, Value v); // 已存在则覆盖
    const Object& members() const { return obj_; }

    /* array 操作 */
    void        push(Value v) { arr_.push_back(std::move(v)); }
    const Array& items() const { return arr_; }

    /* 序列化：indent < 0 紧凑；indent >= 0 每层缩进 indent 个空格 */
    std::string dump(int indent = -1) const;

    /* 解析：失败时置 *error（格式 "offset N: 原因"）并返回 Null */
    static Value parse(const std::string& text, std::string* error);

private:
    explicit Value(Type t) : type_(t) {}

    Type        type_ = Type::Null;
    bool        bool_ = false;
    double      num_  = 0;
    std::string str_;
    Array       arr_;
    Object      obj_;
};

} // namespace box::json
