//=============================================================================
//
// Adventure Game Studio (AGS)
//
// Copyright (C) 1999-2011 Chris Jones and 2011-2026 various contributors
// The full list of copyright holders can be found in the Copyright.txt
// file, which is part of this source code distribution.
//
// The AGS source code is provided under the Artistic License 2.0.
// A copy of this license can be found in the file License.txt and at
// https://opensource.org/license/artistic-2-0/
//
//=============================================================================
#include "util/string_utils.h"
#include <errno.h>
#include <regex>
#include <string.h>
#include "platform/platform.h"
#include "util/math.h"
#include "util/stream.h"
#include "util/string_compat.h"
#include "util/utf8.h"

using namespace AGS::Common;

namespace AGS
{
namespace Common
{

int StrUtil::LexographicalCompare(const String &s1, const String &s2, const char *locale_name)
{
    try
    {
        const auto loc = (locale_name && *locale_name) ? std::locale(locale_name) : std::locale();
        const auto &fac_c = std::use_facet<std::collate<char>>(loc);
        return fac_c.compare(s1.GetCStr(), s1.GetCStr() + s1.GetLength(), s2.GetCStr(), s2.GetCStr() + s2.GetLength());
    }
    catch (const std::runtime_error &)
    {
        return s1.Compare(s2);
    }
}

int StrUtil::LexographicalCompareNoCase(const String &s1, const String &s2, const char *locale_name)
{
    try
    {
        // TODO: find out if there's a way to avoid allocating lowercase strings,
        // and do collation over original strings instead (does C++ stdlib support that?)
        const String s1lower = s1.LowerUTF8();
        const String s2lower = s2.LowerUTF8();
        const auto loc = (locale_name && *locale_name) ? std::locale(locale_name) : std::locale();
        const auto &fac_c = std::use_facet<std::collate<char>>(loc);
        return fac_c.compare(s1lower.GetCStr(), s1lower.GetCStr() + s1lower.GetLength(), s2lower.GetCStr(),
            s2lower.GetCStr() + s2lower.GetLength());
    }
    catch (const std::runtime_error &)
    {
        return Utf8::StrCmpNoCase(s1.GetCStr(), s2.GetCStr());
    }
}

std::unique_ptr<IStrCmp> StrUtil::GetStrCmpImplFor(bool unicode, bool nocase, const char *locale_name)
{
    // NOTE: locale_aware only makes sense in unicode mode
    const bool locale_aware = locale_name != nullptr;
    if (unicode)
    {
        if (nocase)
            return std::unique_ptr<IStrCmp>(
                locale_aware ? (IStrCmp *)new StrCmpLexographicalNoCase(locale_name) : new StrCmpUtf8NoCase());
        else
            return std::unique_ptr<IStrCmp>(
                locale_aware ? (IStrCmp *)new StrCmpLexographical(locale_name) : new StrCmpDirect());
    }
    else
    {
        if (nocase)
            return std::unique_ptr<IStrCmp>(new StrCmpNoCase());
        else
            return std::unique_ptr<IStrCmp>(new StrCmpDirect());
    }
}

String StrUtil::IntToString(int d)
{
    return String::FromFormat("%d", d);
}

inline int StringToIntImpl(const String &s, int radix, int def_val)
{
    if (s.IsEmpty())
        return def_val;
    char *stop_ptr;
    int val = strtol(s.GetCStr(), &stop_ptr, radix);
    return (stop_ptr == s.GetCStr() + s.GetLength()) ? val : def_val;
}

int StrUtil::StringToInt(const String &s, int def_val)
{
    return StringToIntImpl(s, 0, def_val);
}

int StrUtil::StringToIntHex(const String &s, int def_val)
{
    return StringToIntImpl(s, 16, def_val);
}

StrUtil::ConversionError StrUtil::StringToInt(const String &s, int &val, int def_val)
{
    val = def_val;
    if (s.IsEmpty())
        return StrUtil::kFailed;
    char *stop_ptr;
    errno = 0;
    long lval = strtol(s.GetCStr(), &stop_ptr, 0);
    if (stop_ptr != s.GetCStr() + s.GetLength())
        return StrUtil::kFailed;
    if (lval > INT_MAX || lval < INT_MIN || errno == ERANGE)
        return StrUtil::kOutOfRange;
    val = static_cast<int>(lval);
    return StrUtil::kNoError;
}

int64_t StrUtil::StringToInt64(const String &s, int64_t def_val)
{
    if (s.IsEmpty())
        return def_val;
    char *stop_ptr;
    int64_t val = strtoll(s.GetCStr(), &stop_ptr, 0);
    return (stop_ptr == s.GetCStr() + s.GetLength()) ? val : def_val;
}

uint64_t StrUtil::StringToUInt64(const String &s, uint64_t def_val)
{
    if (s.IsEmpty())
        return def_val;
    char *stop_ptr;
    uint64_t val = strtoull(s.GetCStr(), &stop_ptr, 0);
    return (stop_ptr == s.GetCStr() + s.GetLength()) ? val : def_val;
}

float StrUtil::StringToFloat(const String &s, float def_val)
{
    if (s.IsEmpty())
        return def_val;
    char *stop_ptr;
    float val = strtof(s.GetCStr(), &stop_ptr);
    return (stop_ptr == s.GetCStr() + s.GetLength()) ? val : def_val;
}

String StrUtil::WildcardToRegex(const String &wildcard)
{
    // https://stackoverflow.com/questions/40195412/c11-regex-search-for-exact-string-escape
    // matches any characters that need to be escaped in RegEx
    std::regex esc{ R"([-[\]{}()*+?.,\^$|#\s])" };
    std::string sanitized = std::regex_replace(wildcard.GetCStr(), esc, R"(\$&)");
    // convert (now escaped) wildcard "\\*" and "\\?" into ".*" and "." respectively
    String pattern(sanitized.c_str());
    pattern.Replace("\\*", ".*");
    pattern.Replace("\\?", ".");
    return pattern;
}

String StrUtil::Unescape(const String &s)
{
    size_t at = s.FindChar('\\');
    if (at == String::NoIndex)
        return s; // no unescaping necessary, return original string
    char *buf = new char[s.GetLength() + 1];
    strncpy(buf, s.GetCStr(), at);
    char *pb = buf + at;
    for (const char *ptr = s.GetCStr() + at; *ptr; ++ptr)
    {
        if (*ptr != '\\')
        {
            *(pb++) = *ptr;
            continue;
        }

        char next = *(++ptr);
        if (next == 0)
        {
            *(pb++) = '\\'; // a backslash at the end of the string stays
            break;
        }
        if (next >= '0' && next < '8')
        {
            // up to 3 octal digits, max value 255; a zero code is not unescaped
            int code = next - '0';
            const char *last = ptr;
            for (int n = 0; n < 2 && last[1] >= '0' && last[1] < '8' && (code * 8 + (last[1] - '0')) <= 255; ++n)
                code = code * 8 + (*(++last) - '0');
            if (code > 0)
            {
                *(pb++) = static_cast<char>(code);
                ptr = last;
                continue;
            }
        }

        switch (next)
        {
        case 'a':
            *(pb++) = '\a';
            break;
        case 'b':
            *(pb++) = '\b';
            break;
        case 'f':
            *(pb++) = '\f';
            break;
        case 'n':
            *(pb++) = '\n';
            break;
        case 'r':
            *(pb++) = '\r';
            break;
        case 't':
            *(pb++) = '\t';
            break;
        case 'v':
            *(pb++) = '\v';
            break;
        case '\\':
            *(pb++) = '\\';
            break;
        case '\'':
            *(pb++) = '\'';
            break;
        case '\"':
            *(pb++) = '\"';
            break;
        case '\?':
            *(pb++) = '\?';
            break;
        default:
            *(pb++) = next;
            break;
        }
    }
    *pb = 0;
    String dst(buf);
    delete[] buf;
    return dst;
}

String StrUtil::Escape(const String &s)
{
    String dst;
    for (size_t i = 0; i < s.GetLength(); ++i)
    {
        const char c = s[i];
        switch (c)
        {
        case '\a':
            dst.Append("\\a");
            break;
        case '\b':
            dst.Append("\\b");
            break;
        case '\f':
            dst.Append("\\f");
            break;
        case '\n':
            dst.Append("\\n");
            break;
        case '\r':
            dst.Append("\\r");
            break;
        case '\t':
            dst.Append("\\t");
            break;
        case '\v':
            dst.Append("\\v");
            break;
        case '\\':
            dst.Append("\\\\");
            break;
        case '\"':
            dst.Append("\\\"");
            break;
        default:
            if (static_cast<unsigned char>(c) < ' ')
                dst.AppendFmt("\\%03o", static_cast<unsigned char>(c));
            else
                dst.AppendChar(c);
            break;
        }
    }
    return dst;
}

String StrUtil::ReadString(Stream *in)
{
    size_t len = in->ReadInt32();
    if (len > 0)
        return String::FromStreamCount(in, len);
    return String();
}

void StrUtil::ReadString(char *cstr, Stream *in, size_t buf_limit)
{
    size_t len = in->ReadInt32();
    if (buf_limit == 0)
    {
        in->Seek(len);
        return;
    }

    len = std::min(len, buf_limit - 1);
    if (len > 0)
        in->Read(cstr, len);
    cstr[len] = 0;
}

void StrUtil::ReadString(String &s, Stream *in)
{
    size_t len = in->ReadInt32();
    s.ReadCount(in, len);
}

void StrUtil::ReadString(char **cstr, Stream *in)
{
    size_t len = in->ReadInt32();
    *cstr = new char[len + 1];
    if (len > 0)
        in->Read(*cstr, len);
    (*cstr)[len] = 0;
}

void StrUtil::SkipString(Stream *in)
{
    size_t len = in->ReadInt32();
    in->Seek(len);
}

void StrUtil::WriteString(const String &s, Stream *out)
{
    size_t len = s.GetLength();
    len = std::min<size_t>(len, UINT32_MAX);
    out->WriteInt32(static_cast<uint32_t>(len));
    if (len > 0)
        out->Write(s.GetCStr(), len);
}

void StrUtil::WriteString(const char *cstr, Stream *out)
{
    size_t len = strlen(cstr);
    len = std::min<size_t>(len, UINT32_MAX);
    out->WriteInt32(static_cast<uint32_t>(len));
    if (len > 0)
        out->Write(cstr, len);
}

void StrUtil::WriteString(const char *cstr, size_t len, Stream *out)
{
    len = std::min<size_t>(len, UINT32_MAX);
    out->WriteInt32(static_cast<uint32_t>(len));
    if (len > 0)
        out->Write(cstr, len);
}

void StrUtil::WriteFixedString(const String &s, size_t len, Stream *out)
{
    if (!out || len == 0)
        return;

    // truncate and pad using raw bytes
    const String tmp = s.Left(len);
    if (!tmp.IsEmpty())
        out->Write(tmp.GetCStr(), tmp.GetLength());
    out->WriteByteCount(0, len - tmp.GetLength());
}

void StrUtil::WriteFixedString(const char *cstr, size_t len, Stream *out)
{
    WriteFixedString(String::Wrapper(cstr), len, out);
}


String StrUtil::ReadCStr(Stream *in, size_t buf_limit)
{
    return String::FromStream(in, buf_limit);
}

void StrUtil::ReadCStr(char *buf, Stream *in, size_t buf_limit)
{
    if (buf_limit == 0)
    {
        while (in->ReadByte() > 0)
            ;
        return;
    }

    auto ptr = buf;
    auto last = buf + buf_limit - 1;
    for (;;)
    {
        if (ptr >= last)
        {
            *ptr = 0;
            while (in->ReadByte() > 0)
                ; // must still read until 0
            break;
        }

        auto ichar = in->ReadByte();
        if (ichar <= 0)
        {
            *ptr = 0;
            break;
        }
        *ptr = static_cast<char>(ichar);
        ptr++;
    }
}

void StrUtil::ReadCStrCount(char *buf, Stream *in, size_t count)
{
    in->Read(buf, count);
    buf[count - 1] = 0; // for safety
}

char *StrUtil::ReadMallocCStrOrNull(Stream *in)
{
    char buf[1024];
    ReadCStr(buf, in, sizeof(buf));
    return buf[0] != 0 ? ags_strdup(buf) : nullptr;
}

std::string StrUtil::ReadCStrAsStdString(Stream *in)
{
    char buf[1024];
    ReadCStr(buf, in, sizeof(buf));
    return buf;
}

void StrUtil::SkipCStr(Stream *in)
{
    while (in->ReadByte() > 0)
        ;
}

void StrUtil::WriteCStr(const char *cstr, Stream *out)
{
    if (cstr)
        out->Write(cstr, strlen(cstr) + 1);
    else
        out->WriteByte(0);
}

void StrUtil::WriteCStr(const String &s, Stream *out)
{
    out->Write(s.GetCStr(), s.GetLength() + 1);
}

void StrUtil::ReadStringMap(StringMap &map, Stream *in)
{
    size_t count = in->ReadInt32();
    for (size_t i = 0; i < count; ++i)
    {
        String key = StrUtil::ReadString(in);
        String value = StrUtil::ReadString(in);
        map.insert(std::make_pair(key, value));
    }
}

void StrUtil::SkipStringMap(Stream *in)
{
    size_t count = in->ReadInt32();
    for (size_t i = 0; i < count; ++i)
    {
        StrUtil::SkipString(in);
        StrUtil::SkipString(in);
    }
}

void StrUtil::WriteStringMap(const StringMap &map, Stream *out)
{
    out->WriteInt32(static_cast<uint32_t>(map.size()));
    for (const auto &kv : map)
    {
        StrUtil::WriteString(kv.first, out);
        StrUtil::WriteString(kv.second, out);
    }
}

std::pair<String, String> StrUtil::GetKeyValue(const String &s, char key_val_separator)
{
    String key, value;
    const auto at = s.FindChar(key_val_separator);
    if (at != String::NoIndex)
    {
        key = s.Left(at);
        key.Trim();
        value = s.Mid(at + 1);
        value.Trim();
    }
    else
    {
        key = s;
        key.Trim();
    }
    return std::make_pair(key, value);
}

std::vector<String> StrUtil::SplitPreservingDoublequoted(const String &s, char separator)
{
    if (s.IsEmpty())
        std::vector<String>{ "" };
    if (separator == '\"')
        return s.Split(separator);

    std::vector<String> result;
    bool inside_quotes = false;
    size_t begin_at = 0u;
    for (size_t i = 0u; i < s.GetLength(); ++i)
    {
        char c = s[i];
        if (c == '\"')
        {
            inside_quotes = !inside_quotes;
        }
        else if (c == separator)
        {
            if (!inside_quotes)
            {
                result.push_back(s.Mid(begin_at, i - begin_at));
                begin_at = i + 1u;
            }
        }
    }
    // Append last section (it may be empty if separator was a last character)
    result.push_back(s.Mid(begin_at, s.GetLength() - begin_at));
    return result;
}

size_t StrUtil::ConvertUtf8ToAscii(const char *mbstr, const char *loc_name, char *out_cstr, size_t out_sz)
{
    if (out_sz == 0)
        return 0; // no output space
    // TODO: later consider using alternative conversion methods
    // (e.g. see C++11 features), as setlocale is unreliable.
    char old_locale[64];
    snprintf(old_locale, sizeof(old_locale), "%s", setlocale(LC_CTYPE, nullptr));
    if (setlocale(LC_CTYPE, loc_name) == nullptr)
    {
        out_cstr[0] = 0;
        return 0; // failed to set locale
    }
    // First convert utf-8 string into widestring;
    std::vector<wchar_t> wcsbuf; // widechar buffer
    wcsbuf.resize(Utf8::GetLength(mbstr) + 1);
    // NOTE: we don't use mbstowcs, because unfortunately ".utf-8" locale
    // is not normally supported on all systems (e.g. Windows 7 and earlier)
    for (size_t at = 0, chr_sz = 0; *mbstr; mbstr += chr_sz, ++at)
    {
        Utf8::Rune r;
        chr_sz = Utf8::GetChar(mbstr, Utf8::UtfSz, &r);
        wcsbuf[at] = static_cast<wchar_t>(r);
    }
    // Then convert widestring to single-byte string using specified locale
    size_t res_sz = wcstombs(out_cstr, wcsbuf.data(), out_sz);
    setlocale(LC_CTYPE, old_locale);
    if (res_sz == static_cast<std::size_t>(-1))
    {
        out_cstr[0] = 0;
        return 0; // conversion failure
    }
    return res_sz;
}

size_t StrUtil::ConvertUtf8ToAscii(const char *mbstr, const char *loc_name, std::vector<char> &out_cstr)
{
    out_cstr.resize(Utf8::GetLength(mbstr) + 1);
    return ConvertUtf8ToAscii(mbstr, loc_name, out_cstr.data(), out_cstr.size());
}

size_t StrUtil::ConvertUtf8ToWstr(const char *mbstr, wchar_t *out_wcstr, size_t out_sz)
{
    size_t len = 0;
    for (size_t mb_sz = 1; *mbstr && (mb_sz > 0) && (len < out_sz); mbstr += mb_sz, ++out_wcstr, ++len)
    {
        Utf8::Rune r;
        mb_sz = Utf8::GetChar(mbstr, Utf8::UtfSz, &r);
        *out_wcstr = static_cast<wchar_t>(r);
    }
    *out_wcstr = 0;
    return len;
}

size_t StrUtil::ConvertUtf8ToWstr(const char *mbstr, std::vector<wchar_t> &out_wcstr)
{
    out_wcstr.resize(Utf8::GetLength(mbstr) + 1);
    return ConvertUtf8ToWstr(mbstr, out_wcstr.data(), out_wcstr.size());
}

size_t StrUtil::ConvertWstrToUtf8(const wchar_t *wcstr, char *out_mbstr, size_t out_sz)
{
    size_t len = 0;
    for (size_t mb_sz = 1; *wcstr && (mb_sz > 0) && (len + mb_sz < out_sz); ++wcstr, out_mbstr += mb_sz, len += mb_sz)
    {
        mb_sz = Utf8::SetChar(*wcstr, out_mbstr, out_sz - len);
    }
    *out_mbstr = 0;
    return len;
}

size_t StrUtil::ConvertWstrToUtf8(const wchar_t *wcstr, std::vector<char> &out_mbstr)
{
    out_mbstr.resize(wcslen(wcstr) * Utf8::UtfSz + 1);
    return ConvertWstrToUtf8(wcstr, out_mbstr.data(), out_mbstr.size());
}

std::unique_ptr<char[]> StrUtil::Duplicate(const char *cstr)
{
    size_t len = strlen(cstr);
    std::unique_ptr<char[]> buf(new char[len + 1]);
    memcpy(buf.get(), cstr, len + 1);
    return std::move(buf);
}

std::unique_ptr<char[]> StrUtil::Substring(const char *cstr, size_t start, size_t length)
{
    size_t src_len = strlen(cstr);
    start = std::min(start, src_len);
    length = std::min(length, src_len - start);
    std::unique_ptr<char[]> buf(new char[length + 1]);
    memcpy(buf.get(), cstr + start, length);
    buf[length] = 0;
    return std::move(buf);
}

String StrUtil::ApplyTextDirection(const String &text, bool default_rtl)
{
    const Utf8::Rune LRE = 0x202A;
    const Utf8::Rune RLE = 0x202B;

    // We may only cut control characters, but not add any new ones,
    // therefore we allocate a buffer which is at least as large as the input.
    // NOTE: we don't allocate a buffer unless meet control chars (or RTL section);
    // in case whole string is LTR, we just return original string.
    char *dst_buf = nullptr;

    bool is_rtl = default_rtl;
    const char *src_ptr = text.GetCStr();
    const char *sec_begin = src_ptr;
    char *dst_ptr = nullptr;
    for (Utf8::Rune r = Utf8::RuneInvalid; r != 0;)
    {
        size_t c_len = Utf8::GetChar(src_ptr, Utf8::UtfSz, &r);

        if (is_rtl)
        {
            // Right-to-left section goes until a LRE control char or end of string
            if (r == LRE || r == 0)
            {
                if (!dst_buf)
                {
                    dst_buf = new char[text.GetLength() + 1];
                    dst_ptr = dst_buf;
                }

                // RTL section is copied char by char in reverse direction
                // TODO: pick this out to a separate helper function?
                const char *copy_from = src_ptr, *copy_to;
                do
                {
                    copy_to = copy_from;
                    copy_from = Utf8::BackOneChar(copy_to, sec_begin);
                    size_t copy_len = copy_to - copy_from;
                    memcpy(dst_ptr, copy_from, copy_len);
                    dst_ptr += copy_len;
                } while (copy_from != sec_begin);
                is_rtl = false;
                sec_begin = src_ptr + c_len;
            }
        }
        else
        {
            // Left-to-right section goes until a LRE control char or end of string
            if (r == RLE || r == 0)
            {
                // Optimization: if we reached end of string without seeing any control chars,
                // then just return the original string as-is.
                if (r == 0 && (sec_begin == text.GetCStr()))
                    return text;

                if (!dst_buf)
                {
                    dst_buf = new char[text.GetLength() + 1];
                    dst_ptr = dst_buf;
                }

                // LTR section is copied plainly as a sequence of bytes
                size_t sec_length = src_ptr - sec_begin;
                memcpy(dst_ptr, sec_begin, sec_length);
                dst_ptr += sec_length;
                is_rtl = true;
                sec_begin = src_ptr + c_len;
            }
        }
        src_ptr += c_len;
    }
    *dst_ptr = 0;
    return String(dst_buf);
}

static bool TryUTF8LocaleName(const String &try_name, String &got_name)
{
    try
    {
        auto locale = std::locale(try_name.GetCStr());
        got_name = locale.name();
        return true;
    }
    catch (const std::runtime_error &)
    {
    }
    return false;
}

String StrUtil::FindCompatibleUTF8LocaleName(const String &lang_name)
{
    if (lang_name.IsEmpty())
        return "";

    String locale_name = lang_name;
    locale_name.Replace('-', '_');
    // Try several suffix variants which are commonly supported by the C++ runtime libs
    String try_locale = String::FromFormat("%s.utf8", locale_name.GetCStr());
    String got_locale;
    if (TryUTF8LocaleName(try_locale, got_locale))
        return got_locale;
    try_locale = String::FromFormat("%s.utf-8", locale_name.GetCStr());
    if (TryUTF8LocaleName(try_locale, got_locale))
        return got_locale;
    try_locale = String::FromFormat("%s.UTF8", locale_name.GetCStr());
    if (TryUTF8LocaleName(try_locale, got_locale))
        return got_locale;
    try_locale = String::FromFormat("%s.UTF-8", locale_name.GetCStr());
    if (TryUTF8LocaleName(try_locale, got_locale))
        return got_locale;
    return "";
}

} // namespace Common
} // namespace AGS
