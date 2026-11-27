// Характеризаційні тести для nlohmann/json: include/nlohmann/detail/input/string_scan.hpp
// Практична робота №3. Автор: Максаков Артем, ІПЗ-25-1м.
//
// Методика Фезерса: викликати код -> побачити фактичний результат -> записати його як твердження.
// Тести фіксують ПОТОЧНУ поведінку модуля і нічого в ньому не виправляють.
// Позначки категорій у назвах: [типовий], [межа], [помилка], [комбінація].
// Позначка "ХАРАКТЕРИЗАЦІЯ: підозріло" означає поведінку, яка потребує уточнення (див. розділ 6 звіту).
//
// Збирання та покриття: див. characterization/run_coverage.sh

#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include "doctest.h"

#include <nlohmann/detail/input/string_scan.hpp>

#include <cstddef>
#include <cstdint>
#include <random>
#include <string>
#include <vector>

using namespace nlohmann::detail; // NOLINT(google-build-using-namespace)

namespace
{
using bytes = std::vector<unsigned char>;

bytes B(std::initializer_list<int> list)
{
    bytes result;
    for (const int x : list)
    {
        result.push_back(static_cast<unsigned char>(x));
    }
    return result;
}

bytes S(const std::string& s)
{
    return bytes(s.begin(), s.end());
}

// pointer that is never null (even for an empty vector)
const unsigned char* P(const bytes& v)
{
    static const unsigned char dummy = 0;
    return v.empty() ? &dummy : v.data();
}

bytes concat(bytes a, const bytes& b)
{
    a.insert(a.end(), b.begin(), b.end());
    return a;
}

// n copies of 'a'
bytes filler(std::size_t n)
{
    return bytes(n, 'a');
}

std::size_t bulk(const bytes& v)
{
    return scalar_string_bulk_run(P(v), v.size());
}

std::size_t lexbulk(const bytes& v)
{
    return lexer_string_bulk_run(P(v), v.size());
}

std::size_t prefix(const bytes& v)
{
    return valid_utf8_prefix(P(v), v.size());
}

bool valid(const bytes& v)
{
    return valid_utf8_string(P(v), v.size());
}

std::size_t one(const bytes& v)
{
    return validate_one_utf8(P(v), v.size());
}

constexpr std::uint64_t HIGH = 0x8080808080808080ull;
} // namespace

// ---------------------------------------------------------------------------
// is_string_special / is_ascii_copyable / swar_string_special
// ---------------------------------------------------------------------------

TEST_CASE("T01 is_string_special: літери, цифри, пробіл і тильда звичайні [типовий]")
{
    for (const char c : std::string("azAZ09 ~!#$%&'()*+,-./:;<=>?@[]^_`{|}"))
    {
        CHECK_FALSE(is_string_special(static_cast<unsigned char>(c)));
    }
}

TEST_CASE("T02 is_string_special: лапки, зворотна коса, 0x00 і 0x1F спеціальні, 0x20 ні [межа]")
{
    CHECK(is_string_special('"'));
    CHECK(is_string_special('\\'));
    CHECK(is_string_special(0x00));
    CHECK(is_string_special(0x01));
    CHECK(is_string_special(0x1F));
    CHECK_FALSE(is_string_special(0x20));
}

TEST_CASE("T03 is_string_special: DEL (0x7F) звичайний, 0x80 і 0xFF спеціальні [межа]")
{
    CHECK_FALSE(is_string_special(0x7E));
    CHECK_FALSE(is_string_special(0x7F));
    CHECK(is_string_special(0x80));
    CHECK(is_string_special(0xC3));
    CHECK(is_string_special(0xFF));
}

TEST_CASE("T04 is_ascii_copyable: копіюються 93 байти (0x20..0x7E без лапок і зворотної коси) [типовий]")
{
    static_assert(is_ascii_copyable('a'), "constexpr");
    static_assert(!is_ascii_copyable('"'), "constexpr");
    int copyable = 0;
    for (int c = 0; c < 256; ++c)
    {
        copyable += is_ascii_copyable(static_cast<unsigned char>(c)) ? 1 : 0;
    }
    CHECK(copyable == 93);
    CHECK(is_ascii_copyable(0x20));
    CHECK(is_ascii_copyable(0x7E));
    CHECK_FALSE(is_ascii_copyable(0x1F));
    CHECK_FALSE(is_ascii_copyable(0x7F));
    CHECK_FALSE(is_ascii_copyable(0x80));
}

TEST_CASE("T05 is_ascii_copyable та is_string_special розходяться лише на DEL [комбінація]")
{
    // ХАРАКТЕРИЗАЦІЯ: два схожі предикати по-різному ставляться до 0x7F: лексер його копіює,
    // а серіалізатор з ensure_ascii екранує. Це задокументовано в коментарі, але легко переплутати.
    std::vector<int> differ;
    for (int c = 0; c < 256; ++c)
    {
        const auto u = static_cast<unsigned char>(c);
        if (is_string_special(u) == is_ascii_copyable(u))
        {
            continue;
        }
        differ.push_back(c);
    }
    // для кожного байта, окрім 0x7F, один предикат є запереченням іншого; для 0x7F обидва повертають false
    CHECK(differ.size() == 255);
    CHECK(!is_string_special(0x7F));
    CHECK(!is_ascii_copyable(0x7F));
}

TEST_CASE("T06 swar_string_special: звичайні байти дають 0, один спеціальний байт ставить свій старший біт [типовий]")
{
    CHECK(swar_string_special(0x6161616161616161ull) == 0);
    CHECK(swar_string_special(0x2020202020202020ull) == 0);
    CHECK(swar_string_special(0x7E7E7E7E7E7E7E7Eull) == 0);
    for (const std::uint64_t special : {0x22ull, 0x5Cull, 0x1Full, 0x00ull, 0x80ull, 0xFFull})
    {
        for (int k = 7; k >= 0; --k)
        {
            std::uint64_t v = 0x6161616161616161ull;
            v = (v & ~(0xFFull << (8 * k))) | (special << (8 * k));
            // у старшому слові лише найстарший спеціальний байт гарантовано без хибних прапорців
            CHECK((swar_string_special(v) & (0x80ull << (8 * k))) != 0);
        }
    }
}

TEST_CASE("T07 swar_string_special: прапорець у байті k=0 для спеціального символу в байті 0 [межа]")
{
    CHECK(swar_string_special(0x6161616161616122ull) == 0x80ull);
    CHECK(swar_string_special(0x6161616180616161ull) == 0x80000000ull);
}

TEST_CASE("T08 swar_string_special: підозріло - прапорці над першим збігом можуть бути хибними [помилка]")
{
    // ХАРАКТЕРИЗАЦІЯ: підозріло - коментар каже, що старший біт ставиться "у кожному байті, який є
    // спеціальним", але для слова 0x2322 (байт 0 = лапки, байт 1 = 0x23 звичайний) результат має
    // прапорці у всіх вісьми байтах: через позичання при відніманні байти над лапками хибно позначені.
    // Коректний лише НАЙМЕНШИЙ прапорець, і саме його використовують викликачі (count_trailing_zeros).
    const std::uint64_t flagged = swar_string_special(0x0000000000002322ull);
    CHECK(flagged == HIGH);
    CHECK_FALSE(is_string_special(0x23));
    CHECK(count_trailing_zeros(flagged) / 8 == 0);
}

// ---------------------------------------------------------------------------
// find_string_special
// ---------------------------------------------------------------------------

TEST_CASE("T09 find_string_special: нема спеціальних байтів, повертає n для різних довжин [типовий]")
{
    for (const std::size_t n : {0u, 1u, 7u, 8u, 9u, 15u, 16u, 17u, 40u})
    {
        const bytes v = filler(n);
        CHECK(find_string_special(P(v), n) == n);
    }
}

TEST_CASE("T10 find_string_special: спеціальний байт на кожній позиції 0..16 [межа]")
{
    for (const int special : std::initializer_list<int>{'"', '\\', 0x1F, 0x00, 0x80, 0xFF})
    {
        for (std::size_t pos = 0; pos < 17; ++pos)
        {
            bytes v = filler(17);
            v[pos] = static_cast<unsigned char>(special);
            CHECK(find_string_special(P(v), v.size()) == pos);
        }
    }
}

TEST_CASE("T11 find_string_special: 0x20 і DEL не зупиняють, 0x1F зупиняє [межа]")
{
    bytes v = filler(12);
    v[3] = 0x20;
    v[5] = 0x7F;
    CHECK(find_string_special(P(v), v.size()) == 12);
    v[9] = 0x1F;
    CHECK(find_string_special(P(v), v.size()) == 9);
}

TEST_CASE("T12 find_string_special: байти за межею n ігноруються [межа]")
{
    bytes v = filler(20);
    v[10] = '"';
    CHECK(find_string_special(P(v), 10) == 10);
    CHECK(find_string_special(P(v), 11) == 10);
    v[2] = '\\';
    CHECK(find_string_special(P(v), 20) == 2);
}

TEST_CASE("T13 find_string_special: перший із кількох спеціальних байтів [комбінація]")
{
    bytes v = filler(24);
    v[18] = 0x80;
    v[9] = '"';
    v[9 + 8] = '\\';
    CHECK(find_string_special(P(v), v.size()) == 9);
}

// ---------------------------------------------------------------------------
// find_zero_byte
// ---------------------------------------------------------------------------

TEST_CASE("T14 find_zero_byte: нуля немає, повертає n [типовий]")
{
    for (const std::size_t n : {0u, 1u, 7u, 8u, 9u, 16u, 17u})
    {
        const bytes v = filler(n);
        CHECK(find_zero_byte(P(v), n) == n);
    }
}

TEST_CASE("T15 find_zero_byte: нуль на кожній позиції 0..16, перший із двох нулів [межа]")
{
    for (std::size_t pos = 0; pos < 17; ++pos)
    {
        bytes v = filler(17);
        v[pos] = 0;
        CHECK(find_zero_byte(P(v), v.size()) == pos);
        if (pos + 3 < v.size())
        {
            v[pos + 3] = 0;
            CHECK(find_zero_byte(P(v), v.size()) == pos);
        }
    }
}

TEST_CASE("T16 find_zero_byte: нуль за межею n ігнорується, байти 0x01/0x80/0xFF не нулі [межа]")
{
    bytes v = filler(20);
    v[9] = 0;
    CHECK(find_zero_byte(P(v), 9) == 9);
    CHECK(find_zero_byte(P(v), 10) == 9);
    // байти поруч із нулем, на яких класичний прийом SWAR може дати хибне спрацювання
    const bytes tricky = B({0x01, 0x00, 0x80, 0xFF, 'a', 'a', 'a', 'a', 0x01, 0x80, 0xFF, 0x00});
    CHECK(find_zero_byte(P(tricky), tricky.size()) == 1);
    const bytes no_zero = B({0x01, 0x80, 0xFF, 0x7F, 0x02, 0x81, 0xFE, 0x01, 0x01});
    CHECK(find_zero_byte(P(no_zero), no_zero.size()) == no_zero.size());
}

// ---------------------------------------------------------------------------
// find_ascii_copyable_run
// ---------------------------------------------------------------------------

TEST_CASE("T17 find_ascii_copyable_run: звичайний текст копіюється повністю [типовий]")
{
    const bytes v = S("hello world, this is plain text 0123456789");
    CHECK(find_ascii_copyable_run(P(v), v.size()) == v.size());
    CHECK(find_ascii_copyable_run(P(v), 0) == 0);
    CHECK(find_ascii_copyable_run(P(v), 5) == 5);
}

TEST_CASE("T18 find_ascii_copyable_run: зупиняється на лапках, косій, DEL, керуючих і не-ASCII [межа]")
{
    for (const int stop : std::initializer_list<int>{'"', '\\', 0x7F, 0x1F, 0x00, 0x80, 0xFF})
    {
        for (const std::size_t pos : {0u, 3u, 7u, 8u, 12u, 16u})
        {
            bytes v = filler(20);
            v[pos] = static_cast<unsigned char>(stop);
            CHECK(find_ascii_copyable_run(P(v), v.size()) == pos);
        }
    }
}

TEST_CASE("T19 find_ascii_copyable_run: на відміну від find_string_special зупиняється на DEL [комбінація]")
{
    bytes v = filler(17);
    v[7] = 0x7F;
    CHECK(find_string_special(P(v), v.size()) == 17);
    CHECK(find_ascii_copyable_run(P(v), v.size()) == 7);
}

// ---------------------------------------------------------------------------
// validate_one_utf8
// ---------------------------------------------------------------------------

TEST_CASE("T20 validate_one_utf8: коректні 2-, 3- та 4-байтові послідовності [типовий]")
{
    CHECK(one(B({0xC3, 0xA9})) == 2);             // U+00E9
    CHECK(one(B({0xE2, 0x82, 0xAC})) == 3);       // U+20AC
    CHECK(one(B({0xF0, 0x9F, 0x98, 0x80})) == 4); // U+1F600
}

TEST_CASE("T21 validate_one_utf8: межі діапазонів (перша і остання кодові точки кожної довжини) [межа]")
{
    CHECK(one(B({0xC2, 0x80})) == 2);             // U+0080
    CHECK(one(B({0xDF, 0xBF})) == 2);             // U+07FF
    CHECK(one(B({0xE0, 0xA0, 0x80})) == 3);       // U+0800
    CHECK(one(B({0xE1, 0x80, 0x80})) == 3);
    CHECK(one(B({0xEC, 0xBF, 0xBF})) == 3);
    CHECK(one(B({0xED, 0x80, 0x80})) == 3);       // U+D000
    CHECK(one(B({0xED, 0x9F, 0xBF})) == 3);       // U+D7FF
    CHECK(one(B({0xEE, 0x80, 0x80})) == 3);       // U+E000
    CHECK(one(B({0xEF, 0xBF, 0xBF})) == 3);       // U+FFFF
    CHECK(one(B({0xF0, 0x90, 0x80, 0x80})) == 4); // U+10000
    CHECK(one(B({0xF1, 0x80, 0x80, 0x80})) == 4);
    CHECK(one(B({0xF3, 0xBF, 0xBF, 0xBF})) == 4);
    CHECK(one(B({0xF4, 0x80, 0x80, 0x80})) == 4); // U+100000
    CHECK(one(B({0xF4, 0x8F, 0xBF, 0xBF})) == 4); // U+10FFFF
}

TEST_CASE("T22 validate_one_utf8: надмірно довгі форми відхиляються [помилка]")
{
    CHECK(one(B({0xC0, 0x80})) == 0);
    CHECK(one(B({0xC1, 0xBF})) == 0);
    CHECK(one(B({0xE0, 0x80, 0x80})) == 0);
    CHECK(one(B({0xE0, 0x9F, 0xBF})) == 0);
    CHECK(one(B({0xF0, 0x80, 0x80, 0x80})) == 0);
    CHECK(one(B({0xF0, 0x8F, 0xBF, 0xBF})) == 0);
}

TEST_CASE("T23 validate_one_utf8: сурогати U+D800..U+DFFF відхиляються [помилка]")
{
    CHECK(one(B({0xED, 0xA0, 0x80})) == 0);
    CHECK(one(B({0xED, 0xAF, 0xBF})) == 0);
    CHECK(one(B({0xED, 0xBF, 0xBF})) == 0);
}

TEST_CASE("T24 validate_one_utf8: понад U+10FFFF і недопустимі початкові байти [помилка]")
{
    CHECK(one(B({0xF4, 0x90, 0x80, 0x80})) == 0);
    CHECK(one(B({0xF5, 0x80, 0x80, 0x80})) == 0);
    CHECK(one(B({0xF8, 0x88, 0x80, 0x80, 0x80})) == 0);
    CHECK(one(B({0xFE})) == 0);
    CHECK(one(B({0xFF})) == 0);
}

TEST_CASE("T25 validate_one_utf8: самотні продовжувальні байти та хибні хвости [помилка]")
{
    CHECK(one(B({0x80})) == 0);
    CHECK(one(B({0xBF})) == 0);
    CHECK(one(B({0xC3, 0x28})) == 0);
    CHECK(one(B({0xE2, 0x28, 0xA1})) == 0);
    CHECK(one(B({0xE2, 0x82, 0x28})) == 0);
    CHECK(one(B({0xF0, 0x9F, 0x98, 0x28})) == 0);
}

TEST_CASE("T26 validate_one_utf8: усічена послідовність (avail менший за потрібний) дає 0 [межа]")
{
    const bytes euro = B({0xE2, 0x82, 0xAC});
    CHECK(validate_one_utf8(euro.data(), 1) == 0);
    CHECK(validate_one_utf8(euro.data(), 2) == 0);
    CHECK(validate_one_utf8(euro.data(), 3) == 3);
    const bytes emoji = B({0xF0, 0x9F, 0x98, 0x80});
    CHECK(validate_one_utf8(emoji.data(), 3) == 0);
    CHECK(validate_one_utf8(emoji.data(), 4) == 4);
    const bytes two = B({0xC3, 0xA9});
    CHECK(validate_one_utf8(two.data(), 1) == 0);
}

TEST_CASE("T27 validate_one_utf8: повертає довжину однієї послідовності, а не всього буфера [комбінація]")
{
    const bytes v = B({0xC3, 0xA9, 0xE2, 0x82, 0xAC, 'x'});
    CHECK(validate_one_utf8(v.data(), v.size()) == 2);
    CHECK(validate_one_utf8(v.data() + 2, v.size() - 2) == 3);
}

TEST_CASE("T28 validate_one_utf8: ASCII-байт на початку дає 0, так само як і некоректна послідовність [помилка]")
{
    // ХАРАКТЕРИЗАЦІЯ: підозріло - значення 0 означає і "некоректно", і "тут ASCII, обробляє викликач".
    // Заголовок функції каже, що байти < 0x80 сюди не передаються, але перевірки (JSON_ASSERT) немає.
    CHECK(one(S("a")) == 0);
    CHECK(one(B({0x00})) == 0);
    CHECK(one(B({0x7F})) == 0);
}

// ---------------------------------------------------------------------------
// valid_utf8_prefix
// ---------------------------------------------------------------------------

TEST_CASE("T29 valid_utf8_prefix: порожній вхід, ASCII і коректний UTF-8 повертають довжину входу [типовий]")
{
    CHECK(prefix(B({})) == 0);
    CHECK(prefix(S("abc")) == 3);
    CHECK(prefix(S(std::string(100, 'x'))) == 100);
    const bytes mixed = concat(concat(S("caf"), B({0xC3, 0xA9})), concat(B({0xE2, 0x82, 0xAC}), B({0xF0, 0x9F, 0x98, 0x80})));
    CHECK(prefix(mixed) == mixed.size());
}

TEST_CASE("T30 valid_utf8_prefix: лапки, зворотна коса та керуючі символи вважаються звичайними [комбінація]")
{
    // ХАРАКТЕРИЗАЦІЯ: на відміну від scalar_string_bulk_run, ця функція не зупиняється на " \ і \x1F
    const bytes v = B({'a', '"', 'b', '\\', 'c', 0x1F, 0x00, 'd'});
    CHECK(prefix(v) == v.size());
    CHECK(bulk(v) == 1);
}

TEST_CASE("T31 valid_utf8_prefix: некоректний байт після ASCII-блоку вказує на свою позицію [межа]")
{
    for (const std::size_t pos : {0u, 1u, 7u, 8u, 9u, 16u, 20u, 31u})
    {
        bytes v = filler(40);
        v[pos] = 0xFF;
        CHECK(prefix(v) == pos);
        v[pos] = 0x80; // самотній продовжувальний байт
        CHECK(prefix(v) == pos);
    }
}

TEST_CASE("T32 valid_utf8_prefix: усічена послідовність наприкінці вказує на початок послідовності [помилка]")
{
    CHECK(prefix(concat(filler(10), B({0xE2, 0x82}))) == 10);
    CHECK(prefix(concat(filler(10), B({0xF0, 0x9F, 0x98}))) == 10);
    CHECK(prefix(concat(filler(3), B({0xC3}))) == 3);
}

TEST_CASE("T33 valid_utf8_prefix: надмірна довга форма і сурогат зупиняють префікс [помилка]")
{
    CHECK(prefix(concat(S("ab"), B({0xC0, 0x80, 'c'}))) == 2);
    CHECK(prefix(concat(S("ab"), B({0xED, 0xA0, 0x80}))) == 2);
    CHECK(prefix(concat(S("ab"), B({0xF4, 0x90, 0x80, 0x80}))) == 2);
}

// ---------------------------------------------------------------------------
// valid_utf8_string
// ---------------------------------------------------------------------------

TEST_CASE("T34 valid_utf8_string: порожній рядок і короткі ASCII-рядки (n = 0..16) коректні [типовий]")
{
    for (std::size_t n = 0; n <= 16; ++n)
    {
        CHECK(valid(filler(n)));
    }
}

TEST_CASE("T35 valid_utf8_string: короткі рядки з багатобайтовими символами [типовий]")
{
    CHECK(valid(B({0xC3, 0xA9})));
    CHECK(valid(concat(S("caf"), B({0xC3, 0xA9}))));
    CHECK(valid(concat(filler(9), B({0xE2, 0x82, 0xAC}))));
    CHECK(valid(concat(filler(12), B({0xF0, 0x9F, 0x98, 0x80}))));
}

TEST_CASE("T36 valid_utf8_string: короткі некоректні рядки (n <= 16) відхиляються [помилка]")
{
    CHECK_FALSE(valid(B({0x80})));
    CHECK_FALSE(valid(B({0xFF})));
    CHECK_FALSE(valid(B({0xC3})));
    CHECK_FALSE(valid(concat(filler(7), B({0xE2, 0x82}))));
    CHECK_FALSE(valid(concat(filler(10), B({0xC0, 0x80}))));
    CHECK_FALSE(valid(concat(filler(8), B({0xED, 0xA0, 0x80}))));
}

TEST_CASE("T37 valid_utf8_string: довгі ASCII-рядки на межах 16/32 байтів [межа]")
{
    for (const std::size_t n : {17u, 31u, 32u, 33u, 47u, 48u, 64u, 100u, 1000u})
    {
        CHECK(valid(filler(n)));
    }
}

TEST_CASE("T38 valid_utf8_string: 3-байтовий символ на кожній позиції навколо меж блоків [межа]")
{
    for (std::size_t pos = 12; pos <= 40; ++pos)
    {
        bytes v = filler(64);
        v[pos] = 0xE2;
        v[pos + 1] = 0x82;
        v[pos + 2] = 0xAC;
        CHECK(valid(v));
    }
}

TEST_CASE("T39 valid_utf8_string: 4-байтовий символ та 2-байтовий символ на межах блоків [межа]")
{
    for (std::size_t pos = 12; pos <= 40; ++pos)
    {
        bytes v = filler(64);
        v[pos] = 0xF0;
        v[pos + 1] = 0x9F;
        v[pos + 2] = 0x98;
        v[pos + 3] = 0x80;
        CHECK(valid(v));
        bytes w = filler(64);
        w[pos] = 0xC3;
        w[pos + 1] = 0xA9;
        CHECK(valid(w));
    }
}

TEST_CASE("T40 valid_utf8_string: некоректний байт на кожній позиції довгого рядка [помилка]")
{
    for (std::size_t pos = 0; pos < 64; ++pos)
    {
        bytes v = filler(64);
        v[pos] = 0xFF;
        CHECK_FALSE(valid(v));
        v[pos] = 0x80;
        CHECK_FALSE(valid(v));
    }
}

TEST_CASE("T41 valid_utf8_string: усічена та надмірна форми в кінці й середині довгого рядка [помилка]")
{
    CHECK_FALSE(valid(concat(filler(40), B({0xE2, 0x82}))));
    CHECK_FALSE(valid(concat(filler(40), B({0xF0, 0x9F, 0x98}))));
    CHECK_FALSE(valid(concat(concat(filler(40), B({0xC0, 0x80})), filler(10))));
    CHECK_FALSE(valid(concat(concat(filler(40), B({0xED, 0xA0, 0x80})), filler(10))));
    CHECK_FALSE(valid(concat(concat(filler(40), B({0xF4, 0x90, 0x80, 0x80})), filler(10))));
    CHECK(valid(concat(concat(filler(40), B({0xE2, 0x82, 0xAC})), filler(10))));
}

TEST_CASE("T42 valid_utf8_string: довгий багатомовний текст (кирилиця, CJK, емодзі) [комбінація]")
{
    bytes v;
    for (int i = 0; i < 8; ++i)
    {
        v = concat(v, S("Hello, "));
        v = concat(v, B({0xD0, 0x9F, 0xD1, 0x80, 0xD0, 0xB8, 0xD0, 0xB2, 0xD1, 0x96, 0xD1, 0x82})); // Привіт
        v = concat(v, B({0xE4, 0xBD, 0xA0, 0xE5, 0xA5, 0xBD}));                                     // 你好
        v = concat(v, B({0xF0, 0x9F, 0x98, 0x80}));                                                 // емодзі
    }
    CHECK(valid(v));
    CHECK(prefix(v) == v.size());
    v.push_back(0xE4);
    v.push_back(0xBD);
    CHECK_FALSE(valid(v));
}

// ---------------------------------------------------------------------------
// scalar_string_bulk_run / lexer_string_bulk_run
// ---------------------------------------------------------------------------

TEST_CASE("T43 scalar_string_bulk_run: звичайний текст проходить повністю, порожній дає 0 [типовий]")
{
    CHECK(bulk(B({})) == 0);
    CHECK(bulk(S("abc")) == 3);
    CHECK(bulk(S("The quick brown fox jumps over the lazy dog")) == 43);
    CHECK(bulk(filler(1000)) == 1000);
}

TEST_CASE("T44 scalar_string_bulk_run: зупиняється перед лапками, косою та керуючим символом [межа]")
{
    for (const int stop : std::initializer_list<int>{'"', '\\', 0x00, 0x09, 0x0A, 0x1F})
    {
        for (const std::size_t pos : {0u, 1u, 7u, 8u, 15u, 16u, 17u, 31u, 32u, 45u})
        {
            bytes v = filler(64);
            v[pos] = static_cast<unsigned char>(stop);
            CHECK(bulk(v) == pos);
        }
    }
}

TEST_CASE("T45 scalar_string_bulk_run: 0x20 і DEL (0x7F) проходять як звичайні [межа]")
{
    const bytes v = B({'a', 0x20, 0x7F, 'b', 0x7E, ' '});
    CHECK(bulk(v) == v.size());
}

TEST_CASE("T46 scalar_string_bulk_run: коректний UTF-8 проходить, перед некоректним зупиняється [типовий]")
{
    const bytes ok = concat(S("caf"), B({0xC3, 0xA9, 0xE2, 0x82, 0xAC, 0xF0, 0x9F, 0x98, 0x80}));
    CHECK(bulk(ok) == ok.size());
    CHECK(bulk(concat(S("ab"), B({0xFF, 'c'}))) == 2);
    CHECK(bulk(concat(S("ab"), B({0xC3}))) == 2);
    CHECK(bulk(concat(S("abc"), B({0xE2, 0x82}))) == 3);
}

TEST_CASE("T47 scalar_string_bulk_run: послідовність у кінці, усічена на межі буфера, не входить у серію [межа]")
{
    for (std::size_t pad = 0; pad < 40; ++pad)
    {
        const bytes v = concat(filler(pad), B({0xF0, 0x9F, 0x98})); // три з чотирьох байтів
        CHECK(bulk(v) == pad);
    }
}

TEST_CASE("T48 scalar_string_bulk_run: серія CJK-тексту без звичайних символів проходить повністю [комбінація]")
{
    bytes v;
    for (int i = 0; i < 30; ++i)
    {
        v = concat(v, B({0xE4, 0xBD, 0xA0}));
    }
    CHECK(bulk(v) == v.size());
    v = concat(v, S("\"tail"));
    CHECK(bulk(v) == 90);
}

TEST_CASE("T49 scalar_string_bulk_run: некоректний байт у різних місцях серії багатобайтових символів [помилка]")
{
    bytes base;
    for (int i = 0; i < 20; ++i)
    {
        base = concat(base, B({0xD0, 0xB0})); // а
    }
    for (std::size_t seq = 0; seq < 20; ++seq)
    {
        bytes v = base;
        v[seq * 2 + 1] = 0x41; // хибний хвіст замість продовжувального байта
        CHECK(bulk(v) == seq * 2);
    }
}

TEST_CASE("T50 lexer_string_bulk_run дає той самий результат, що й scalar_string_bulk_run [комбінація]")
{
    std::vector<bytes> samples = {
        B({}), S("abc"), S("a\"b"), S("a\\b"), B({'a', 0x1F}), B({'a', 0xFF, 'b'}),
        concat(filler(50), S("\"")), concat(filler(50), B({0xC3, 0xA9, '"'})),
        concat(concat(filler(20), B({0xE2, 0x82})), filler(5)), concat(filler(70), B({0xF0, 0x9F, 0x98, 0x80})),
    };
    for (const bytes& v : samples)
    {
        CHECK(lexbulk(v) == bulk(v));
    }
    for (std::size_t pos = 0; pos < 70; ++pos)
    {
        bytes v = filler(70);
        v[pos] = '"';
        CHECK(lexbulk(v) == pos);
        v[pos] = 0xFF;
        CHECK(lexbulk(v) == pos);
    }
}

TEST_CASE("T51 scalar_string_bulk_run: довгий текст з багатобайтовими символами і лапками наприкінці [комбінація]")
{
    bytes v;
    for (int i = 0; i < 10; ++i)
    {
        v = concat(v, S("key-"));
        v = concat(v, B({0xD0, 0x9F, 0xD1, 0x80, 0xD0, 0xB8, 0xD0, 0xB2, 0xD1, 0x96, 0xD1, 0x82}));
    }
    const std::size_t clean = v.size();
    v = concat(v, S("\", \"next\": 1"));
    CHECK(bulk(v) == clean);
    CHECK(lexbulk(v) == clean);
}

// ---------------------------------------------------------------------------
// hex_codepoint
// ---------------------------------------------------------------------------

TEST_CASE("T52 hex_codepoint: типові чотирицифрові значення [типовий]")
{
    CHECK(hex_codepoint(reinterpret_cast<const unsigned char*>("0000")) == 0);
    CHECK(hex_codepoint(reinterpret_cast<const unsigned char*>("0041")) == 0x41);
    CHECK(hex_codepoint(reinterpret_cast<const unsigned char*>("00e9")) == 0xE9);
    CHECK(hex_codepoint(reinterpret_cast<const unsigned char*>("20AC")) == 0x20AC);
    CHECK(hex_codepoint(reinterpret_cast<const unsigned char*>("d83d")) == 0xD83D);
}

TEST_CASE("T53 hex_codepoint: межі 0000 і FFFF, будь-який регістр літер [межа]")
{
    CHECK(hex_codepoint(reinterpret_cast<const unsigned char*>("ffff")) == 0xFFFF);
    CHECK(hex_codepoint(reinterpret_cast<const unsigned char*>("FFFF")) == 0xFFFF);
    CHECK(hex_codepoint(reinterpret_cast<const unsigned char*>("AbCd")) == 0xABCD);
    CHECK(hex_codepoint(reinterpret_cast<const unsigned char*>("aBcD")) == 0xABCD);
    CHECK(hex_codepoint(reinterpret_cast<const unsigned char*>("0001")) == 1);
    CHECK(hex_codepoint(reinterpret_cast<const unsigned char*>("1000")) == 0x1000);
}

TEST_CASE("T54 hex_codepoint: нешістнадцяткові символи на будь-якій позиції дають -1 [помилка]")
{
    // символи з обох боків меж діапазонів '0'..'9', 'A'..'F', 'a'..'f', плюс службові байти
    for (const int bad : std::initializer_list<int>{'/', ':', '@', 'G', 'g', '`', 'x', 'X', ' ', '+', '-', '.', 0x00, 0x80, 0xFF})
    {
        for (int k = 0; k < 4; ++k)
        {
            unsigned char digits[4] = {'1', '2', '3', '4'};
            digits[k] = static_cast<unsigned char>(bad);
            CHECK(hex_codepoint(digits) == -1);
        }
    }
}

TEST_CASE("T55 hex_codepoint: читає рівно 4 байти і ігнорує наступні [комбінація]")
{
    CHECK(hex_codepoint(reinterpret_cast<const unsigned char*>("12345")) == 0x1234);
    CHECK(hex_codepoint(reinterpret_cast<const unsigned char*>("1234\"zzz")) == 0x1234);
    // префікси, які схожі на числа, не приймаються
    CHECK(hex_codepoint(reinterpret_cast<const unsigned char*>("0x12")) == -1);
    CHECK(hex_codepoint(reinterpret_cast<const unsigned char*>("+123")) == -1);
    CHECK(hex_codepoint(reinterpret_cast<const unsigned char*>(" 123")) == -1);
}

// ---------------------------------------------------------------------------
// диференціальна перевірка проти простих еталонних реалізацій
// ---------------------------------------------------------------------------

namespace
{
std::size_t ref_seq(const unsigned char* p, std::size_t n)
{
    const unsigned c = p[0];
    std::size_t len = 0;
    unsigned cp = 0;
    if (c < 0x80)
    {
        return 1;
    }
    if (c >= 0xC2 && c <= 0xDF)
    {
        len = 2;
        cp = c & 0x1Fu;
    }
    else if ((c & 0xF0u) == 0xE0u)
    {
        len = 3;
        cp = c & 0x0Fu;
    }
    else if (c >= 0xF0 && c <= 0xF4)
    {
        len = 4;
        cp = c & 0x07u;
    }
    else
    {
        return 0;
    }
    if (n < len)
    {
        return 0;
    }
    for (std::size_t i = 1; i < len; ++i)
    {
        if ((p[i] & 0xC0u) != 0x80u)
        {
            return 0;
        }
        cp = (cp << 6) | (p[i] & 0x3Fu);
    }
    if ((len == 3 && cp < 0x800) || (len == 4 && (cp < 0x10000 || cp > 0x10FFFF)) || (cp >= 0xD800 && cp <= 0xDFFF))
    {
        return 0;
    }
    return len;
}

std::size_t ref_prefix(const bytes& d)
{
    std::size_t i = 0;
    while (i < d.size())
    {
        const std::size_t l = ref_seq(&d[i], d.size() - i);
        if (l == 0)
        {
            break;
        }
        i += l;
    }
    return i;
}

std::size_t ref_bulk(const bytes& d)
{
    std::size_t i = 0;
    while (i < d.size())
    {
        const unsigned char c = d[i];
        if (c == '"' || c == '\\' || c < 0x20)
        {
            break;
        }
        const std::size_t l = ref_seq(&d[i], d.size() - i);
        if (l == 0)
        {
            break;
        }
        i += l;
    }
    return i;
}

std::size_t ref_find(const bytes& d, bool (*pred)(unsigned char))
{
    for (std::size_t i = 0; i < d.size(); ++i)
    {
        if (pred(d[i]))
        {
            return i;
        }
    }
    return d.size();
}

bool is_zero(unsigned char c)
{
    return c == 0;
}
bool not_copyable(unsigned char c)
{
    return !is_ascii_copyable(c);
}
} // namespace

TEST_CASE("T56 усі функції збігаються з еталонними реалізаціями на 30000 випадкових входах (фіксоване зерно) [комбінація]")
{
    std::mt19937_64 gen(20261127);
    const unsigned char alphabet[] = {'a', 'b', '"', '\\', 0x00, 0x1F, 0x20, 0x7E, 0x7F, 0x80, 0xBF, 0xC0, 0xC2, 0xDF, 0xE0, 0xE1, 0xED,
                                      0xEF, 0xF0, 0xF4, 0xF5, 0xFF, 0xA0, 0x9F, 0x8F, 0x90};
    std::size_t mismatches = 0;
    for (int iteration = 0; iteration < 30000; ++iteration)
    {
        const std::size_t n = gen() % 90;
        bytes d(n);
        const auto mode = gen() % 3;
        for (std::size_t i = 0; i < n; ++i)
        {
            d[i] = mode == 0 ? static_cast<unsigned char>(gen())
                   : mode == 1 ? alphabet[gen() % sizeof(alphabet)]
                   : (gen() % 10 != 0 ? 'a' : alphabet[gen() % sizeof(alphabet)]);
        }
        mismatches += prefix(d) == ref_prefix(d) ? 0 : 1;
        mismatches += valid(d) == (ref_prefix(d) == n) ? 0 : 1;
        mismatches += bulk(d) == ref_bulk(d) ? 0 : 1;
        mismatches += lexbulk(d) == ref_bulk(d) ? 0 : 1;
        mismatches += find_string_special(P(d), n) == ref_find(d, is_string_special) ? 0 : 1;
        mismatches += find_zero_byte(P(d), n) == ref_find(d, is_zero) ? 0 : 1;
        mismatches += find_ascii_copyable_run(P(d), n) == ref_find(d, not_copyable) ? 0 : 1;
        if (n > 0 && d[0] >= 0x80)
        {
            mismatches += one(d) == ref_seq(d.data(), n) ? 0 : 1;
        }
    }
    CHECK(mismatches == 0);
}
