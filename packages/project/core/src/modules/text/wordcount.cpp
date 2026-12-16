// text.wordcount —— 字数统计：字节 / 字符 / CJK / 英文词 / 行 / 段
#include "abi/registry.hpp"
#include "box/box.h"
#include "support/json.hpp"

#include <cstdint>
#include <string>

namespace {

using box::json::Value;

/* 解码下一个 UTF-8 码点；非法首字节按单字节回退（长度计入 1） */
uint32_t next_cp(const std::string& s, size_t* i) {
    const uint8_t c = uint8_t(s[*i]);
    const size_t rem = s.size() - *i;
    auto cont = [&](size_t k) { return k < rem && (uint8_t(s[*i + k]) & 0xC0) == 0x80; };
    uint32_t cp = 0;
    int extra = 0;
    if ((c & 0x80) == 0) {
        cp = c;
    } else if ((c & 0xE0) == 0xC0 && cont(1)) {
        cp = c & 0x1F;
        extra = 1;
    } else if ((c & 0xF0) == 0xE0 && cont(1) && cont(2)) {
        cp = c & 0x0F;
        extra = 2;
    } else if ((c & 0xF8) == 0xF0 && cont(1) && cont(2) && cont(3)) {
        cp = c & 0x07;
        extra = 3;
    } else {
        *i += 1; // 非法字节：按单字节计
        return 0xFFFD;
    }
    for (int k = 1; k <= extra; k++) cp = (cp << 6) | (uint8_t(s[*i + k]) & 0x3F);
    *i += size_t(extra) + 1;
    return cp;
}

bool is_space_cp(uint32_t cp) {
    return cp == ' ' || cp == '\t' || cp == '\n' || cp == '\r' || cp == '\v' ||
           cp == '\f' || cp == 0x3000 /*全角空格*/;
}

bool is_cjk(uint32_t cp) {
    return (cp >= 0x2E80 && cp <= 0x9FFF)    // CJK 部首/汉字/注音
           || (cp >= 0x3040 && cp <= 0x30FF) // 假名
           || (cp >= 0xAC00 && cp <= 0xD7AF) // 谚文
           || (cp >= 0xF900 && cp <= 0xFAFF) // 兼容汉字
           || (cp >= 0x20000 && cp <= 0x2FA1F); // 扩展区
}

std::string fmt_summary(int64_t bytes, int64_t chars, int64_t words, int64_t lines,
                        int64_t paragraphs) {
    return "字节 " + std::to_string(bytes) + " · 字符 " + std::to_string(chars) +
           " · 词 " + std::to_string(words) + " · 行 " + std::to_string(lines) + " · 段 " +
           std::to_string(paragraphs);
}

int invoke(const char* request_json, char** out_response_json) {
    if (!request_json || !out_response_json) {
        box::set_error("text.wordcount: null argument");
        return BOX_ERR_ARGS;
    }
    std::string err;
    Value req = Value::parse(request_json, &err);
    if (!err.empty()) {
        box::set_error("text.wordcount: 请求不是合法 JSON: " + err);
        return BOX_ERR_ARGS;
    }
    const Value* text = req.find("text");
    if (!text || !text->is_string()) {
        box::set_error("text.wordcount: 缺少字符串参数 text");
        return BOX_ERR_ARGS;
    }
    const std::string& s = text->as_string();

    size_t chars = 0, chars_no_space = 0, cjk = 0;
    size_t i = 0;
    while (i < s.size()) {
        const uint32_t cp = next_cp(s, &i);
        chars++;
        if (!is_space_cp(cp)) {
            chars_no_space++;
            if (is_cjk(cp)) cjk++;
        }
    }

    // 英文单词：空白分隔且至少含一个字母/数字的连续片段
    size_t ascii_words = 0;
    {
        bool in_word = false;
        bool word_has_alnum = false;
        const auto is_ws = [](char c) { return c == ' ' || c == '\t' || c == '\n' ||
                                               c == '\r' || c == '\v' || c == '\f'; };
        for (char c : s) {
            if (is_ws(c)) {
                if (in_word && word_has_alnum) ascii_words++;
                in_word = false;
                word_has_alnum = false;
            } else {
                in_word = true;
                if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9'))
                    word_has_alnum = true;
            }
        }
        if (in_word && word_has_alnum) ascii_words++;
    }

    // 行：按 '\n' 计（无换行且非空 = 1 行；空文本 = 0 行）
    size_t lines = 0;
    if (!s.empty()) {
        lines = 1;
        for (char c : s)
            if (c == '\n') lines++;
        if (s.back() == '\n') lines--; // 末尾换行不构成新行
    }

    // 段：连续非空行算一段
    size_t paragraphs = 0;
    {
        bool in_para = false;
        for (char c : s) {
            const bool blank = (c == '\n');
            if (blank) {
                in_para = false;
            } else if (!in_para) {
                in_para = true;
                paragraphs++;
            }
        }
    }

    Value resp = Value::object();
    resp.set("ok", true);
    resp.set("bytes", int64_t(s.size()));
    resp.set("chars", int64_t(chars));
    resp.set("chars_no_space", int64_t(chars_no_space));
    resp.set("cjk_chars", int64_t(cjk));
    resp.set("ascii_words", int64_t(ascii_words));
    resp.set("words", int64_t(cjk + ascii_words)); // 通行口径：CJK 逐字 + 英文按词
    resp.set("lines", int64_t(lines));
    resp.set("paragraphs", int64_t(paragraphs));
    resp.set("text", fmt_summary(int64_t(s.size()), int64_t(chars), int64_t(cjk + ascii_words),
                                 int64_t(lines), int64_t(paragraphs)));
    *out_response_json = box::dup_cstr(resp.dump());
    return *out_response_json ? BOX_OK : BOX_ERR_INTERNAL;
}

static const box::Module box_module_wordcount = {
    "text.wordcount",
    "text",
    "字数统计",
    R"([{"name":"text","type":"string","multiline":true,"required":true}])",
    R"({"type":"string","copyable":true})",
    &invoke,
};

BOX_REGISTER_MODULE(box_module_wordcount)

} // namespace
