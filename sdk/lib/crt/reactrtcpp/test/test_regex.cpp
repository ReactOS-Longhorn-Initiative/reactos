/*
 * PROJECT:     ReactOS C++ Standard Library
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     Tests for <regex>
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#include <regex>
#include <sstream>
#include <string>
#include <vector>
#include "rtcpptest.h"

namespace
{
    namespace rc = std::regex_constants;

    /* Error code a pattern raises, or 0 when it compiles */
    int
    CompileError(
        const char *Pattern,
        std::regex::flag_type Flags = std::regex::ECMAScript)
    {
        try
        {
            std::regex Re(Pattern, Flags);
            (void)Re;
        }
        catch (const std::regex_error &Error)
        {
            return static_cast<int>(Error.code());
        }
        return 0;
    }

    int
    CompileError(
        const std::string &Pattern,
        std::regex::flag_type Flags = std::regex::ECMAScript)
    {
        return CompileError(Pattern.c_str(), Flags);
    }

    /* First match of Pattern in Text, or "<none>" */
    std::string
    Find(
        const char *Pattern,
        const std::string &Text,
        std::regex::flag_type Flags = std::regex::ECMAScript,
        rc::match_flag_type MatchFlags = rc::match_default)
    {
        std::smatch Match;

        if (!std::regex_search(Text, Match, std::regex(Pattern, Flags), MatchFlags))
            return "<none>";
        return Match.str();
    }

    std::string
    Group(
        const char *Pattern,
        const std::string &Text,
        size_t Index,
        std::regex::flag_type Flags = std::regex::ECMAScript)
    {
        std::smatch Match;

        if (!std::regex_search(Text, Match, std::regex(Pattern, Flags)))
            return "<none>";
        if (!Match[Index].matched)
            return "<unmatched>";
        return Match.str(Index);
    }

    bool
    Full(
        const char *Pattern,
        const std::string &Text,
        std::regex::flag_type Flags = std::regex::ECMAScript)
    {
        return std::regex_match(Text, std::regex(Pattern, Flags));
    }

    /* A traits that maps every digit to '0', to check the engine goes through translate */
    struct DigitFoldTraits : std::regex_traits<char>
    {
        char
        translate(
            char Char) const
        {
            return Char >= '0' && Char <= '9' ? '0' : Char;
        }
    };
}

RTCPP_TEST(regex_literal_and_search)
{
    RTCPP_CHECK(Full("abc", "abc"));
    RTCPP_CHECK(!Full("abc", "abcd"));
    RTCPP_CHECK(!Full("abc", "ab"));
    RTCPP_CHECK(std::regex_search("xxabcxx", std::regex("abc")));
    RTCPP_CHECK(!std::regex_search("xxabxx", std::regex("abc")));
    RTCPP_CHECK(Find("b+", "aabbbcc") == "bbb");
    RTCPP_CHECK(Full("", ""));
    RTCPP_CHECK(std::regex_search("", std::regex("")));
    RTCPP_CHECK(Find("", "abc") == "");

    std::cmatch Match;
    RTCPP_CHECK(std::regex_search("hello world", Match, std::regex("o w")));
    RTCPP_CHECK(Match.ready());
    RTCPP_CHECK(Match.size() == 1);
    RTCPP_CHECK(Match.position() == 4);
    RTCPP_CHECK(Match.length() == 3);
    RTCPP_CHECK(Match.prefix().str() == "hell");
    RTCPP_CHECK(Match.suffix().str() == "orld");
    RTCPP_CHECK(Match.prefix().matched && Match.suffix().matched);

    RTCPP_CHECK(!std::regex_search("abc", Match, std::regex("z")));
    RTCPP_CHECK(Match.ready() && Match.empty() && Match.size() == 0);

    std::regex Empty;
    RTCPP_CHECK(!std::regex_search("abc", Empty));
    RTCPP_CHECK(!std::regex_match("", Empty));
    RTCPP_CHECK(Empty.mark_count() == 0);
}

RTCPP_TEST(regex_ecma_quantifiers)
{
    RTCPP_CHECK(Find("a*", "aaab") == "aaa");
    RTCPP_CHECK(Find("a+", "baaab") == "aaa");
    RTCPP_CHECK(Find("ba?", "baab") == "ba");
    RTCPP_CHECK(Find("a{2}", "aaaa") == "aa");
    RTCPP_CHECK(Find("a{2,}", "aaaa") == "aaaa");
    RTCPP_CHECK(Find("a{1,3}", "aaaaa") == "aaa");
    RTCPP_CHECK(Find("a{0}b", "aab") == "b");
    RTCPP_CHECK(Find("a+?", "aaa") == "a");
    RTCPP_CHECK(Find("a*?b", "aaab") == "aaab");
    RTCPP_CHECK(Find("<.*?>", "<a><b>") == "<a>");
    RTCPP_CHECK(Find("<.*>", "<a><b>") == "<a><b>");
    RTCPP_CHECK(Find("a{2,3}?", "aaaa") == "aa");
    RTCPP_CHECK(Find("(ab)+", "ababab") == "ababab");
    RTCPP_CHECK(Find("(ab)+?", "ababab") == "ab");
    RTCPP_CHECK(Find("(?:ab){2}", "abababab") == "abab");
    RTCPP_CHECK(Find("(a|b)*c", "ababc") == "ababc");
    RTCPP_CHECK(Group("(a|b)*c", "ababc", 1) == "b");
    RTCPP_CHECK(Full("(?:a|ab)(?:c|bcd)(?:d*)", "abcd"));
    RTCPP_CHECK(Group("(a|ab)(c|bcd)(d*)", "abcd", 1) == "a");
    RTCPP_CHECK(Group("(a|ab)(c|bcd)(d*)", "abcd", 2) == "bcd");

    /* A counted repeat of a group expands without trouble */
    std::string Long;
    for (int Index = 0; Index < 1000; Index++)
        Long += "ab";
    RTCPP_CHECK(Full("(ab){1000}", Long));
    RTCPP_CHECK(!Full("(ab){1001}", Long));
    RTCPP_CHECK(Full("(?:ab){500,}", Long));
    RTCPP_CHECK(Full("a{0,100000}", std::string(5000, 'a')));
}

RTCPP_TEST(regex_ecma_groups_and_backrefs)
{
    std::smatch Match;
    const std::string Text = "John Smith";

    RTCPP_CHECK(std::regex_match(Text, Match, std::regex("(\\w+) (\\w+)")));
    RTCPP_CHECK(Match.size() == 3);
    RTCPP_CHECK(Match[1] == "John");
    RTCPP_CHECK(Match[2] == "Smith");
    RTCPP_CHECK(Match.position(2) == 5);
    RTCPP_CHECK(Match.length(2) == 5);

    RTCPP_CHECK(Full("(a+)b\\1", "aabaa"));
    RTCPP_CHECK(!Full("(a+)b\\1", "aaba"));
    RTCPP_CHECK(Full("(.)(.)\\2\\1", "abba"));
    RTCPP_CHECK(Full("(?:(a)|b)\\1", "b"));
    RTCPP_CHECK(Full("(a)\\1", "aA", std::regex::icase));

    /* Captures inside a loop are reset on every pass */
    std::smatch Loop;
    const std::string LoopText = "zaacbbbcac";
    RTCPP_CHECK(std::regex_match(LoopText, Loop, std::regex("(z)((a+)?(b+)?(c))*")));
    RTCPP_CHECK(Loop[1] == "z");
    RTCPP_CHECK(Loop[2] == "ac");
    RTCPP_CHECK(Loop[3] == "a");
    RTCPP_CHECK(!Loop[4].matched);
    RTCPP_CHECK(Loop[5] == "c");

    /* A pass that matches nothing ends the loop */
    RTCPP_CHECK(Full("(a*)*", ""));
    RTCPP_CHECK(Full("(a*)*", "aaa"));
    RTCPP_CHECK(Full("(a*)+", "b") == false);
    RTCPP_CHECK(Find("(a*)+", "b") == "");
    RTCPP_CHECK(Group("(a*)*", "b", 1) == "<unmatched>");
    RTCPP_CHECK(Full("(?:a?)*b", "aab"));

    /* Unmatched groups report [last, last) */
    std::smatch Optional;
    const std::string OptText = "ac";
    RTCPP_CHECK(std::regex_match(OptText, Optional, std::regex("a(b)?c")));
    RTCPP_CHECK(!Optional[1].matched);
    RTCPP_CHECK(Optional[1].first == OptText.end());
    RTCPP_CHECK(Optional[1].length() == 0);
    RTCPP_CHECK(Optional[1].str().empty());
    RTCPP_CHECK(!Optional[7].matched);

    RTCPP_CHECK(std::regex("(a)(?:b)(c(d))").mark_count() == 3);
    RTCPP_CHECK(std::regex("(a)(b)", std::regex::nosubs).mark_count() == 0);

    std::smatch NoSubs;
    const std::string NoSubText = "ab";
    RTCPP_CHECK(std::regex_match(NoSubText, NoSubs, std::regex("(a)(b)", std::regex::nosubs)));
    RTCPP_CHECK(NoSubs.size() == 1);
}

RTCPP_TEST(regex_ecma_lookahead)
{
    RTCPP_CHECK(Find("a(?=b)", "acab") == "a");
    RTCPP_CHECK(Group("(a)(?=b)", "acab", 1) == "a");
    RTCPP_CHECK(Find("\\w+(?=!)", "hi there!") == "there");
    RTCPP_CHECK(Find("a(?!b)", "abac") == "a");
    RTCPP_CHECK(std::regex_search(std::string("abac"), std::regex("a(?!b)c")));
    RTCPP_CHECK(!std::regex_search(std::string("abab"), std::regex("a(?!b)")));

    /* ECMA-262 examples */
    std::smatch Match;
    const std::string First = "baaabac";
    RTCPP_CHECK(std::regex_search(First, Match, std::regex("(?=(a+))a*b\\1")));
    RTCPP_CHECK(Match.str() == "aba");
    RTCPP_CHECK(Match[1] == "a");

    const std::string Second = "baaabaac";
    RTCPP_CHECK(std::regex_search(Second, Match, std::regex("(.*?)a(?!(a+)b\\2c)\\2(.*)")));
    RTCPP_CHECK(Match.str() == "baaabaac");
    RTCPP_CHECK(Match[1] == "ba");
    RTCPP_CHECK(!Match[2].matched);
    RTCPP_CHECK(Match[3] == "abaac");

    /* Lookahead does not backtrack into itself */
    RTCPP_CHECK(!Full("(?=(a+))a\\1", "aaa"));
    RTCPP_CHECK(Full("(?=(a+))\\1", "aaa"));
    RTCPP_CHECK(Full("(?=(a+))\\1b", "aab"));

    /* Passwords: digit and letter somewhere, length 6 or more */
    const std::regex Password("(?=.*\\d)(?=.*[a-z]).{6,}");
    RTCPP_CHECK(std::regex_match("abc123", Password));
    RTCPP_CHECK(!std::regex_match("abcdef", Password));
    RTCPP_CHECK(!std::regex_match("a1", Password));

    RTCPP_CHECK(CompileError("(?=a)*") == rc::error_badrepeat);
    RTCPP_CHECK(CompileError("(?<a)") == rc::error_paren);
}

RTCPP_TEST(regex_ecma_classes)
{
    RTCPP_CHECK(Find("\\d+", "abc123def") == "123");
    RTCPP_CHECK(Find("\\D+", "123abc456") == "abc");
    RTCPP_CHECK(Find("\\s+", "a \t\nb") == " \t\n");
    RTCPP_CHECK(Find("\\S+", "  ab  ") == "ab");
    RTCPP_CHECK(Find("\\w+", "!!foo_bar9!!") == "foo_bar9");
    RTCPP_CHECK(Find("\\W+", "ab!?cd") == "!?");
    RTCPP_CHECK(Find("[abc]+", "xxbcaxx") == "bca");
    RTCPP_CHECK(Find("[^abc]+", "abxyzc") == "xyz");
    RTCPP_CHECK(Find("[a-f0-3]+", "zzfa01e9") == "fa01e");
    RTCPP_CHECK(Find("[\\d.]+", "v1.25b") == "1.25");
    RTCPP_CHECK(Find("[\\D]+", "12ab34") == "ab");
    RTCPP_CHECK(Find("[^\\d\\s]+", "1 ab 2") == "ab");
    RTCPP_CHECK(Find("[\\w-]+", "a-b_c d") == "a-b_c");
    RTCPP_CHECK(Find("[-a]+", "x-a-y") == "-a-");
    RTCPP_CHECK(Find("[a-]+", "x-a-y") == "-a-");
    RTCPP_CHECK(Find("[\\]]+", "a]]b") == "]]");
    RTCPP_CHECK(Find("[[:alpha:]]+", "12abC34") == "abC");
    RTCPP_CHECK(Find("[[:digit:][:space:]]+", "ab1 2cd") == "1 2");
    RTCPP_CHECK(Find("[[:upper:]]+", "abCDef") == "CD");
    RTCPP_CHECK(Find("[[:xdigit:]]+", "xyzBEEFg") == "BEEF");
    RTCPP_CHECK(Find("[[:punct:]]+", "ab!@#cd") == "!@#");
    RTCPP_CHECK(Find("[[.hyphen.]]+", "a-b") == "-");
    RTCPP_CHECK(Find("[[=a=]]+", "xxaAyy") == "aA");
    RTCPP_CHECK(Find("[\\x41-\\x43]+", "xxABCDxx") == "ABC");
    RTCPP_CHECK(Find("\\u0041\\x42", "zABz") == "AB");
    RTCPP_CHECK(Find("\\cJ", "a\nb") == "\n");
    RTCPP_CHECK(Find("\\t\\n\\r\\v\\f", "x\t\n\r\v\fy") == "\t\n\r\v\f");
    RTCPP_CHECK(Find("[\\b]", "a\bb") == "\b");
    RTCPP_CHECK(Find("\\0", std::string("a\0b", 3)) == std::string(1, '\0'));
    RTCPP_CHECK(Find("\\.\\*\\+\\?\\(\\)\\[\\]\\{\\}\\|\\^\\$\\\\\\/", ".*+?()[]{}|^$\\/") == ".*+?()[]{}|^$\\/");
    RTCPP_CHECK(Find("a.c", "abc") == "abc");
    RTCPP_CHECK(Find("a.c", "a\nc") == "<none>");
    RTCPP_CHECK(Find("a.c", "a\rc") == "<none>");
    RTCPP_CHECK(Find("[^]", "ab") == "a");
    RTCPP_CHECK(Find("a[]b", "ab") == "<none>");
    RTCPP_CHECK(Find("]}", "a]}b") == "]}");
}

RTCPP_TEST(regex_ecma_anchors)
{
    RTCPP_CHECK(Find("^abc", "abcabc") == "abc");
    RTCPP_CHECK(Find("^abc", "xabc") == "<none>");
    RTCPP_CHECK(Find("abc$", "abcabc") == "abc");
    RTCPP_CHECK(Find("abc$", "abcx") == "<none>");
    RTCPP_CHECK(Find("^$", "") == "");
    RTCPP_CHECK(Find("^b", "a\nb") == "<none>");
    RTCPP_CHECK(Find("^b", "a\nb", std::regex::ECMAScript | std::regex::multiline) == "b");
    RTCPP_CHECK(Find("a$", "a\nb", std::regex::ECMAScript | std::regex::multiline) == "a");
    RTCPP_CHECK(Find("a$", "a\nb") == "<none>");
    RTCPP_CHECK(Find("^\\w+$", "one\ntwo\r\nthree", std::regex::ECMAScript | std::regex::multiline) == "one");

    RTCPP_CHECK(Find("\\bfoo\\b", "a foo b") == "foo");
    RTCPP_CHECK(Find("\\bfoo\\b", "afoob") == "<none>");
    RTCPP_CHECK(Find("\\Boo\\B", "foob") == "oo");
    RTCPP_CHECK(Find("\\B", "ab") == "");
    RTCPP_CHECK(Find("\\b", "  ") == "<none>");

    RTCPP_CHECK(CompileError("^*") == rc::error_badrepeat);
    RTCPP_CHECK(CompileError("\\b+") == rc::error_badrepeat);

    std::sregex_iterator Lines;
    const std::string Text = "l1\nl2\nl3";
    std::regex LineStart("^l\\d", std::regex::ECMAScript | std::regex::multiline);
    int Count = 0;
    for (std::sregex_iterator Scan(Text.begin(), Text.end(), LineStart); Scan != Lines; ++Scan)
        Count++;
    RTCPP_CHECK(Count == 3);

    std::regex Plain("^l\\d");
    Count = 0;
    for (std::sregex_iterator Scan(Text.begin(), Text.end(), Plain); Scan != Lines; ++Scan)
        Count++;
    RTCPP_CHECK(Count == 1);
}

RTCPP_TEST(regex_match_flags)
{
    const std::regex Start("^a");
    const std::regex End("a$");
    const std::regex Word("\\ba");

    RTCPP_CHECK(std::regex_search("ab", Start));
    RTCPP_CHECK(!std::regex_search("ab", Start, rc::match_not_bol));
    RTCPP_CHECK(std::regex_search("ba", End));
    RTCPP_CHECK(!std::regex_search("ba", End, rc::match_not_eol));
    RTCPP_CHECK(std::regex_search("ab", Word));
    RTCPP_CHECK(!std::regex_search("ab", Word, rc::match_not_bow));
    RTCPP_CHECK(!std::regex_search("ba", std::regex("a\\b"), rc::match_not_eow));
    RTCPP_CHECK(std::regex_search("ba", std::regex("a\\b")));

    /* match_prev_avail: the character before first is real, so ^ and \b look at it */
    const char *Text = "xab";
    RTCPP_CHECK(!std::regex_search(Text + 1, Text + 3, Start, rc::match_prev_avail));
    RTCPP_CHECK(!std::regex_search(Text + 1, Text + 3, Word, rc::match_prev_avail));
    RTCPP_CHECK(std::regex_search(Text + 1, Text + 3, Start, rc::match_prev_avail | rc::match_not_bol) == false);
    const char *Spaced = " ab";
    RTCPP_CHECK(std::regex_search(Spaced + 1, Spaced + 3, Word, rc::match_prev_avail));

    /* match_not_null and match_continuous */
    std::cmatch Match;
    RTCPP_CHECK(std::regex_search("bab", Match, std::regex("a*")));
    RTCPP_CHECK(Match.length() == 0);
    RTCPP_CHECK(std::regex_search("bab", Match, std::regex("a*"), rc::match_not_null));
    RTCPP_CHECK(Match.str() == "a");
    RTCPP_CHECK(!std::regex_search("bab", std::regex("a"), rc::match_continuous));
    RTCPP_CHECK(std::regex_search("abb", std::regex("a"), rc::match_continuous));
    RTCPP_CHECK(!std::regex_match("", std::regex("a*"), rc::match_not_null));

    /* match_any accepts the first match even for the POSIX grammars */
    RTCPP_CHECK(std::regex_search("abcd", Match, std::regex("a|ab|abc", std::regex::extended), rc::match_any));
    RTCPP_CHECK(Match.length() >= 1);
}

RTCPP_TEST(regex_icase_and_collate)
{
    RTCPP_CHECK(Full("hello", "HeLLo", std::regex::icase));
    RTCPP_CHECK(!Full("hello", "HeLLo"));
    RTCPP_CHECK(Find("[a-c]+", "xxABCxx", std::regex::icase) == "ABC");
    RTCPP_CHECK(Find("[A-C]+", "xxabcxx", std::regex::icase) == "abc");
    RTCPP_CHECK(Find("[[:lower:]]+", "abCD", std::regex::icase) == "abCD");
    RTCPP_CHECK(Find("[[:lower:]]+", "abCD") == "ab");
    RTCPP_CHECK(Find("[^x]+", "aXxb", std::regex::icase) == "a");
    RTCPP_CHECK(Find("[a-c]+", "zbcaz", std::regex::collate) == "bca");
    RTCPP_CHECK(Full("\\w+", "AbC", std::regex::icase | std::regex::collate));

    std::basic_regex<char, DigitFoldTraits> Folded("a5b");
    RTCPP_CHECK(std::regex_match("a7b", Folded));
    RTCPP_CHECK(!std::regex_match("a7c", Folded));
}

RTCPP_TEST(regex_posix_longest)
{
    RTCPP_CHECK(Find("a|ab|abc", "abcd") == "a");
    RTCPP_CHECK(Find("a|ab|abc", "abcd", std::regex::extended) == "abc");
    RTCPP_CHECK(Find("a|ab|abc", "abcd", std::regex::egrep) == "abc");
    RTCPP_CHECK(Find("a|ab|abc", "abcd", std::regex::awk) == "abc");
    RTCPP_CHECK(Find("(a|ab)(c|bcd)", "abcd", std::regex::extended) == "abcd");
    RTCPP_CHECK(Find("(a*)(ab)*b", "aabb", std::regex::extended) == "aabb");
    RTCPP_CHECK(Find("x*", "xxxy", std::regex::extended) == "xxx");
    RTCPP_CHECK(Find("(wee|week)(knights|night)", "weeknights", std::regex::extended) == "weeknights");
    RTCPP_CHECK(Find("(a|ab)(c|bcd)(d*)", "abcd", std::regex::extended) == "abcd");
}

RTCPP_TEST(regex_posix_basic)
{
    const auto Basic = std::regex::basic;

    RTCPP_CHECK(Full("a\\{2\\}", "aa", Basic));
    RTCPP_CHECK(Full("a\\{2,\\}", "aaaa", Basic));
    RTCPP_CHECK(Full("a\\{1,2\\}b", "aab", Basic));
    RTCPP_CHECK(Full("\\(ab\\)\\1", "abab", Basic));
    RTCPP_CHECK(Full("\\(a\\)\\(b\\)\\2\\1", "abba", Basic));
    RTCPP_CHECK(Full("*a", "*a", Basic));
    RTCPP_CHECK(Full("\\(*a\\)", "*a", Basic));
    RTCPP_CHECK(Find("^*a", "*a", Basic) == "*a");
    RTCPP_CHECK(Full("a+?|", "a+?|", Basic));
    RTCPP_CHECK(Full("(a)", "(a)", Basic));
    RTCPP_CHECK(Full("a{2}", "a{2}", Basic));
    RTCPP_CHECK(Full("a*b", "aaab", Basic));
    RTCPP_CHECK(Full("a.c", "a\nc", Basic));
    RTCPP_CHECK(Full("[]a]*", "]a]", Basic));
    RTCPP_CHECK(Full("[^]a]", "b", Basic));
    RTCPP_CHECK(!Full("[^]a]", "]", Basic));
    RTCPP_CHECK(Full("[a\\]*", "a\\a", Basic));
    RTCPP_CHECK(Full("\\.\\*\\[\\]\\^\\$\\\\", ".*[]^$\\", Basic));
    RTCPP_CHECK(Find("a$b", "a$b", Basic) == "a$b");
    RTCPP_CHECK(Find("x^", "x^", Basic) == "x^");
    RTCPP_CHECK(Find("^ab$", "ab", Basic) == "ab");
    RTCPP_CHECK(Find("\\(^a\\)", "ab", Basic) == "a");

    RTCPP_CHECK(CompileError("\\(a", Basic) == rc::error_paren);
    RTCPP_CHECK(CompileError("a\\)", Basic) == rc::error_paren);
    RTCPP_CHECK(CompileError("\\1\\(a\\)", Basic) == rc::error_backref);
    RTCPP_CHECK(CompileError("a\\{1", Basic) == rc::error_brace);
    RTCPP_CHECK(CompileError("a\\{x\\}", Basic) == rc::error_badbrace);
    RTCPP_CHECK(CompileError("\\{1\\}", Basic) == rc::error_badrepeat);
    RTCPP_CHECK(CompileError("\\n", Basic) == rc::error_escape);
}

RTCPP_TEST(regex_posix_extended_and_awk)
{
    const auto Extended = std::regex::extended;

    RTCPP_CHECK(Full("(ab|cd)+", "abcdab", Extended));
    RTCPP_CHECK(Full("a{2,3}", "aaa", Extended));
    RTCPP_CHECK(Full("a+b?c*", "aac", Extended));
    RTCPP_CHECK(Full("\\(\\)\\|\\*\\+\\?\\{\\}", "()|*+?{}", Extended));
    RTCPP_CHECK(Full("[[:alpha:]_][[:alnum:]_]*", "_id9", Extended));
    RTCPP_CHECK(Full("a**", "aaa", Extended));
    RTCPP_CHECK(Full("()a", "a", Extended));
    RTCPP_CHECK(Find("b$|^a", "ab", Extended) == "a");

    RTCPP_CHECK(CompileError("*a", Extended) == rc::error_badrepeat);
    RTCPP_CHECK(CompileError("(*a)", Extended) == rc::error_badrepeat);
    RTCPP_CHECK(CompileError("a|*b", Extended) == rc::error_badrepeat);
    RTCPP_CHECK(CompileError("a)", Extended) == rc::error_paren);
    RTCPP_CHECK(CompileError("\\1", Extended) == rc::error_escape);
    RTCPP_CHECK(CompileError("\\n", Extended) == rc::error_escape);
    RTCPP_CHECK(CompileError("a{3,2}", Extended) == rc::error_badbrace);

    const auto Awk = std::regex::awk;
    RTCPP_CHECK(Full("\\101\\102", "AB", Awk));
    RTCPP_CHECK(Full("a\\tb\\nc", "a\tb\nc", Awk));
    RTCPP_CHECK(Full("\\\"\\/", "\"/", Awk));
    RTCPP_CHECK(Full("[\\t]+", "\t\t", Awk));
    RTCPP_CHECK(Full("\\.", ".", Awk));
    RTCPP_CHECK(CompileError("\\q", Awk) == rc::error_escape);
}

RTCPP_TEST(regex_grep_lines)
{
    RTCPP_CHECK(Find("abc\ndef", "xxdefxx", std::regex::grep) == "def");
    RTCPP_CHECK(Find("abc\ndef", "xxabcxx", std::regex::grep) == "abc");
    RTCPP_CHECK(Find("a+\nb+", "xbbbx", std::regex::egrep) == "bbb");
    RTCPP_CHECK(Find("a+\nb+", "x+a+x", std::regex::grep) == "a+");
    RTCPP_CHECK(Find("^x\ny$", "zy", std::regex::grep) == "y");
    RTCPP_CHECK(CompileError("\\(a\nb\\)", std::regex::grep) == rc::error_paren);
}

RTCPP_TEST(regex_errors)
{
    RTCPP_CHECK(CompileError("(") == rc::error_paren);
    RTCPP_CHECK(CompileError("(a") == rc::error_paren);
    RTCPP_CHECK(CompileError(")") == rc::error_paren);
    RTCPP_CHECK(CompileError("a)") == rc::error_paren);
    RTCPP_CHECK(CompileError("[a") == rc::error_brack);
    RTCPP_CHECK(CompileError("[") == rc::error_brack);
    RTCPP_CHECK(CompileError("[[:alpha:") == rc::error_brack);
    RTCPP_CHECK(CompileError("a{2,1}") == rc::error_badbrace);
    RTCPP_CHECK(CompileError("a{") == rc::error_brace);
    RTCPP_CHECK(CompileError("a{1") == rc::error_brace);
    RTCPP_CHECK(CompileError("a{x}") == rc::error_badbrace);
    RTCPP_CHECK(CompileError("*a") == rc::error_badrepeat);
    RTCPP_CHECK(CompileError("+") == rc::error_badrepeat);
    RTCPP_CHECK(CompileError("a**") == rc::error_badrepeat);
    RTCPP_CHECK(CompileError("{1}") == rc::error_badrepeat);
    RTCPP_CHECK(CompileError("[z-a]") == rc::error_range);
    RTCPP_CHECK(CompileError("[\\d-z]") == rc::error_range);
    RTCPP_CHECK(CompileError("\\") == rc::error_escape);
    RTCPP_CHECK(CompileError("\\q") == rc::error_escape);
    RTCPP_CHECK(CompileError("\\x4") == rc::error_escape);
    RTCPP_CHECK(CompileError("\\u12G4") == rc::error_escape);
    RTCPP_CHECK(CompileError("\\c1") == rc::error_escape);
    RTCPP_CHECK(CompileError("\\01") == rc::error_escape);
    RTCPP_CHECK(CompileError("[[:nosuch:]]") == rc::error_ctype);
    RTCPP_CHECK(CompileError("[[.nosuch.]]") == rc::error_collate);
    RTCPP_CHECK(CompileError("\\2(a)") == rc::error_backref);
    RTCPP_CHECK(CompileError("(a)\\2") == rc::error_backref);
    RTCPP_CHECK(CompileError("(a)\\1", std::regex::ECMAScript | std::regex::nosubs) == rc::error_backref);
    RTCPP_CHECK(CompileError("\\1(a)") == 0);
    RTCPP_CHECK(CompileError("a{2}{3}") == rc::error_badrepeat);

    try
    {
        std::regex Bad("[b-a]");
        RTCPP_CHECK(false);
    }
    catch (const std::regex_error &Error)
    {
        RTCPP_CHECK(Error.code() == rc::error_range);
        RTCPP_CHECK(Error.what() != nullptr && Error.what()[0] != 0);
    }
    catch (...)
    {
        RTCPP_CHECK(false);
    }

    /* Deep nesting is refused instead of running out of stack */
    const int Deep = CompileError(std::string(10000, '('));
    RTCPP_CHECK(Deep == rc::error_stack || Deep == rc::error_paren);
    const int DeepLook = CompileError(std::string(5000, '(') + std::string(5000, ')'));
    RTCPP_CHECK(DeepLook == rc::error_stack);
    RTCPP_CHECK(CompileError("a" + std::string(10000, '*'), std::regex::extended) == rc::error_stack);
    RTCPP_CHECK(CompileError("a" + std::string(100, '*'), std::regex::extended) == 0);
    std::string Nested = std::string(200, '(') + "a" + std::string(200, ')');
    RTCPP_CHECK(Full(Nested.c_str(), "a"));
    RTCPP_CHECK(std::regex(Nested).mark_count() == 200);
}

RTCPP_TEST(regex_complexity_guard)
{
    const std::string Text(30, 'a');
    bool Threw = false;
    bool Result = true;

    try
    {
        Result = std::regex_match(Text, std::regex("(a*)*b"));
    }
    catch (const std::regex_error &Error)
    {
        Threw = true;
        RTCPP_CHECK(Error.code() == rc::error_complexity || Error.code() == rc::error_stack);
    }
    RTCPP_CHECK(Threw || !Result);

    Threw = false;
    Result = true;
    try
    {
        Result = std::regex_search(Text + "c", std::regex("(a|aa)+b"));
    }
    catch (const std::regex_error &Error)
    {
        Threw = true;
        RTCPP_CHECK(Error.code() == rc::error_complexity || Error.code() == rc::error_stack);
    }
    RTCPP_CHECK(Threw || !Result);

    /* Plain linear work on a long input stays within budget */
    std::string Big(200000, 'x');
    Big += "needle";
    RTCPP_CHECK(Find("ne+dle$", Big) == "needle");
    RTCPP_CHECK(std::regex_match(Big, std::regex(".*needle")));
    RTCPP_CHECK(std::regex_match(Big, std::regex("(?:x|y)*needle")));
}

RTCPP_TEST(regex_iterators)
{
    const std::string Text = "a1b22c333";
    const std::regex Digits("\\d+");
    std::vector<std::string> Found;
    std::vector<long long> Positions;

    for (std::sregex_iterator Scan(Text.begin(), Text.end(), Digits), Done; Scan != Done; ++Scan)
    {
        Found.push_back(Scan->str());
        Positions.push_back(Scan->position());
    }
    RTCPP_CHECK(Found.size() == 3);
    RTCPP_CHECK(Found.size() == 3 && Found[0] == "1" && Found[1] == "22" && Found[2] == "333");
    RTCPP_CHECK(Positions.size() == 3 && Positions[0] == 1 && Positions[1] == 3 && Positions[2] == 6);

    /* Empty matches advance one character at a time */
    const std::string Empty = "baaac";
    const std::regex Stars("a*");
    std::vector<long long> EmptyPos;
    std::vector<std::string> EmptyText;
    for (std::sregex_iterator Scan(Empty.begin(), Empty.end(), Stars), Done; Scan != Done; ++Scan)
    {
        EmptyPos.push_back(Scan->position());
        EmptyText.push_back(Scan->str());
    }
    RTCPP_CHECK(EmptyPos.size() == 4);
    RTCPP_CHECK(EmptyPos.size() == 4 && EmptyPos[0] == 0 && EmptyPos[1] == 1 && EmptyPos[2] == 4 && EmptyPos[3] == 5);
    RTCPP_CHECK(EmptyText.size() == 4 && EmptyText[1] == "aaa" && EmptyText[3].empty());

    /* The prefix of a later match starts where the previous one ended */
    std::sregex_iterator Second(Text.begin(), Text.end(), Digits);
    ++Second;
    RTCPP_CHECK(Second->prefix().str() == "b");

    std::sregex_iterator Copy = Second;
    RTCPP_CHECK(Copy == Second);
    Copy++;
    RTCPP_CHECK(Copy != Second);
    RTCPP_CHECK(std::sregex_iterator() == std::sregex_iterator());

    const char *Words = "one two  three";
    int Count = 0;
    const std::regex WordRe("\\w+");
    for (std::cregex_iterator Scan(Words, Words + 14, WordRe), Done; Scan != Done; ++Scan)
        Count++;
    RTCPP_CHECK(Count == 3);
}

RTCPP_TEST(regex_token_iterators)
{
    const std::string Csv = "a,b,,c";
    const std::regex Comma(",");
    std::vector<std::string> Fields;

    for (std::sregex_token_iterator Scan(Csv.begin(), Csv.end(), Comma, -1), Done; Scan != Done; ++Scan)
        Fields.push_back(Scan->str());
    RTCPP_CHECK(Fields.size() == 4);
    RTCPP_CHECK(Fields.size() == 4 && Fields[0] == "a" && Fields[1] == "b" && Fields[2].empty() && Fields[3] == "c");

    /* No trailing empty field after a final separator */
    const std::string Trailing = "a,b,";
    Fields.clear();
    for (std::sregex_token_iterator Scan(Trailing.begin(), Trailing.end(), Comma, -1), Done; Scan != Done; ++Scan)
        Fields.push_back(Scan->str());
    RTCPP_CHECK(Fields.size() == 2);

    /* No match at all gives the whole text as the one field */
    const std::string Whole = "abc";
    Fields.clear();
    for (std::sregex_token_iterator Scan(Whole.begin(), Whole.end(), Comma, -1), Done; Scan != Done; ++Scan)
        Fields.push_back(Scan->str());
    RTCPP_CHECK(Fields.size() == 1 && Fields[0] == "abc");

    const std::string Pairs = "k1=v1;k2=v2";
    const std::regex Pair("(\\w+)=(\\w+)");
    Fields.clear();
    for (std::sregex_token_iterator Scan(Pairs.begin(), Pairs.end(), Pair, { 2, 1 }), Done; Scan != Done; ++Scan)
        Fields.push_back(Scan->str());
    RTCPP_CHECK(Fields.size() == 4 && Fields[0] == "v1" && Fields[1] == "k1" && Fields[2] == "v2" && Fields[3] == "k2");

    const int Which[] = { 0, -1 };
    Fields.clear();
    for (std::sregex_token_iterator Scan(Pairs.begin(), Pairs.end(), Pair, Which), Done; Scan != Done; ++Scan)
        Fields.push_back(Scan->str());
    RTCPP_CHECK(Fields.size() == 4 && Fields[0] == "k1=v1" && Fields[1].empty() && Fields[2] == "k2=v2" && Fields[3] == ";");

    std::vector<int> Subs{ 1 };
    std::sregex_token_iterator First(Pairs.begin(), Pairs.end(), Pair, Subs);
    std::sregex_token_iterator Copy = First;
    RTCPP_CHECK(Copy == First);
    RTCPP_CHECK(*Copy == "k1");
    ++Copy;
    RTCPP_CHECK(*Copy == "k2");
    RTCPP_CHECK(Copy != First);
    std::sregex_token_iterator Assigned;
    Assigned = Copy;
    RTCPP_CHECK(Assigned == Copy && Assigned->str() == "k2");
}

RTCPP_TEST(regex_replace_and_format)
{
    const std::regex Swap("(\\w+) (\\w+)");
    RTCPP_CHECK(std::regex_replace(std::string("hello world"), Swap, "$2 $1") == "world hello");
    RTCPP_CHECK(std::regex_replace(std::string("a-b"), std::regex("-"), "[$&]") == "a[-]b");
    RTCPP_CHECK(std::regex_replace(std::string("a-b"), std::regex("-"), "$$") == "a$b");
    RTCPP_CHECK(std::regex_replace(std::string("a-b"), std::regex("-"), "<$`|$'>") == "a<a|b>b");
    RTCPP_CHECK(std::regex_replace(std::string("abc"), std::regex("b"), "$9") == "ac");
    RTCPP_CHECK(std::regex_replace(std::string("abc"), std::regex("(b)"), "$10") == "ab0c");
    RTCPP_CHECK(std::regex_replace(std::string("abc"), std::regex("(b)"), "$x") == "a$xc");
    RTCPP_CHECK(std::regex_replace(std::string("aaa"), std::regex("a"), "b") == "bbb");
    RTCPP_CHECK(std::regex_replace(std::string("aaa"), std::regex("a"), "b", rc::format_first_only) == "baa");
    RTCPP_CHECK(std::regex_replace(std::string("xay"), std::regex("a"), "b", rc::format_no_copy) == "b");
    RTCPP_CHECK(std::regex_replace(std::string("ab cd"), Swap, "\\2-\\1 & \\&", rc::format_sed) == "cd-ab ab cd &");
    RTCPP_CHECK(std::regex_replace(std::string("abc"), std::regex("x*"), "-") == "-a-b-c-");
    RTCPP_CHECK(std::regex_replace(std::string("none"), std::regex("z"), "y") == "none");
    RTCPP_CHECK(std::regex_replace("C string", std::regex("string"), "text") == "C text");
    RTCPP_CHECK(std::regex_replace("C string", std::regex("string"), std::string("str")) == "C str");
    RTCPP_CHECK(std::regex_replace(std::string("ab"), std::regex("b"), std::string("[$&]")) == "a[b]");

    std::string Out;
    const std::string Source = "1 2 3";
    std::regex_replace(std::back_inserter(Out), Source.begin(), Source.end(), std::regex("\\d"), "<$&>");
    RTCPP_CHECK(Out == "<1> <2> <3>");

    std::smatch Match;
    const std::string Text = "key=value";
    RTCPP_CHECK(std::regex_match(Text, Match, std::regex("(\\w+)=(\\w+)")));
    RTCPP_CHECK(Match.format("$2:$1") == "value:key");
    RTCPP_CHECK(Match.format(std::string("[$0]")) == "[key=value]");
    RTCPP_CHECK(Match.format("\\2:&", rc::format_sed) == "value:key=value");
    std::string Formatted;
    Match.format(std::back_inserter(Formatted), std::string("$1!"));
    RTCPP_CHECK(Formatted == "key!");
}

RTCPP_TEST(regex_sub_match_compare)
{
    std::smatch Match;
    const std::string Text = "abc def";
    RTCPP_CHECK(std::regex_search(Text, Match, std::regex("(\\w+) (\\w+)")));

    const std::ssub_match &First = Match[1];
    const std::ssub_match &Second = Match[2];
    RTCPP_CHECK(First == "abc");
    RTCPP_CHECK("abc" == First);
    RTCPP_CHECK(First != "abd");
    RTCPP_CHECK(First < "abd");
    RTCPP_CHECK(First == std::string("abc"));
    RTCPP_CHECK(std::string("abc") == First);
    RTCPP_CHECK(First < Second);
    RTCPP_CHECK(Second > First);
    RTCPP_CHECK((First <=> Second) < 0);
    RTCPP_CHECK(First.compare(Second) < 0);
    RTCPP_CHECK(First.compare("abc") == 0);
    RTCPP_CHECK(First.compare(std::string("abb")) > 0);
    RTCPP_CHECK(First.length() == 3);
    RTCPP_CHECK(static_cast<std::string>(First) == "abc");

    std::smatch Single;
    const std::string Letter = "x";
    RTCPP_CHECK(std::regex_match(Letter, Single, std::regex(".")));
    RTCPP_CHECK(Single[0] == 'x');
    RTCPP_CHECK(Single[0] < 'y');

    std::ostringstream Stream;
    Stream << First << '|' << Second;
    RTCPP_CHECK(Stream.str() == "abc|def");

    std::smatch Again;
    RTCPP_CHECK(std::regex_search(Text, Again, std::regex("(\\w+) (\\w+)")));
    RTCPP_CHECK(Again == Match);
    std::smatch Other;
    RTCPP_CHECK(!(Other == Match));
    RTCPP_CHECK(std::smatch() == std::smatch());

    Again.swap(Other);
    RTCPP_CHECK(Other == Match && !Again.ready());
    swap(Again, Other);
    RTCPP_CHECK(Again == Match);

    std::pmr::smatch Pmr;
    const std::pmr::string PmrText = "abc def";
    RTCPP_CHECK(std::regex_search(PmrText, Pmr, std::regex("d(e)")));
    RTCPP_CHECK(Pmr[1] == "e");
}

RTCPP_TEST(regex_wide_and_traits)
{
    const std::wstring Text = L"Hello World 42";
    std::wsmatch Match;
    RTCPP_CHECK(std::regex_search(Text, Match, std::wregex(L"(\\w+) (\\w+)")));
    RTCPP_CHECK(Match[2] == L"World");
    RTCPP_CHECK(std::regex_replace(Text, std::wregex(L"\\d+"), L"#") == L"Hello World #");
    RTCPP_CHECK(std::regex_match(L"ABC", std::wregex(L"[a-c]+", std::wregex::icase)));
    RTCPP_CHECK(std::regex_search(L"x\u2028y", std::wregex(L"^y", std::wregex::ECMAScript | std::wregex::multiline)));
    RTCPP_CHECK(!std::regex_search(L"x\u2028y", std::wregex(L"x.y")));
    RTCPP_CHECK(std::regex_match(L"\u00e9", std::wregex(L"\\u00e9")));

    std::wcmatch WideC;
    RTCPP_CHECK(std::regex_match(L"a1", WideC, std::wregex(L"[[:alpha:]][[:digit:]]")));

    std::regex_traits<char> Traits;
    const char Digit[] = "digit";
    const char Word[] = "w";
    const char Upper[] = "upper";
    const char Bad[] = "bogus";
    RTCPP_CHECK(Traits.isctype('5', Traits.lookup_classname(Digit, Digit + 5)));
    RTCPP_CHECK(!Traits.isctype('x', Traits.lookup_classname(Digit, Digit + 5)));
    RTCPP_CHECK(Traits.isctype('_', Traits.lookup_classname(Word, Word + 1)));
    RTCPP_CHECK(!Traits.isctype('-', Traits.lookup_classname(Word, Word + 1)));
    RTCPP_CHECK(!Traits.isctype('a', Traits.lookup_classname(Upper, Upper + 5)));
    RTCPP_CHECK(Traits.isctype('a', Traits.lookup_classname(Upper, Upper + 5, true)));
    RTCPP_CHECK(Traits.lookup_classname(Bad, Bad + 5) == 0);
    RTCPP_CHECK(Traits.value('7', 8) == 7);
    RTCPP_CHECK(Traits.value('8', 8) == -1);
    RTCPP_CHECK(Traits.value('f', 16) == 15);
    RTCPP_CHECK(Traits.value('z', 16) == -1);
    RTCPP_CHECK(Traits.translate_nocase('Q') == 'q');
    RTCPP_CHECK(std::regex_traits<char>::length("abcd") == 4);
    const char Tilde[] = "tilde";
    const char Single[] = "x";
    RTCPP_CHECK(Traits.lookup_collatename(Tilde, Tilde + 5) == "~");
    RTCPP_CHECK(Traits.lookup_collatename(Single, Single + 1) == "x");
    const char Ab[] = "ab";
    const char Ac[] = "ac";
    RTCPP_CHECK(Traits.transform(Ab, Ab + 2) < Traits.transform(Ac, Ac + 2));
    RTCPP_CHECK(Traits.getloc() == std::locale());

    std::regex Imbued("abc");
    Imbued.imbue(std::locale::classic());
    RTCPP_CHECK(!std::regex_search("abc", Imbued));
    Imbued.assign("abc");
    RTCPP_CHECK(std::regex_search("abc", Imbued));
}

RTCPP_TEST(regex_basic_regex_api)
{
    const std::string Pattern = "a(b)c";
    std::regex FromString(Pattern);
    std::regex FromRange(Pattern.begin(), Pattern.end());
    std::regex FromCount("a(b)cXYZ", 5);
    std::regex FromList{ 'a', 'b' };
    std::basic_regex Deduced(Pattern.begin(), Pattern.end());

    RTCPP_CHECK(FromString.mark_count() == 1);
    RTCPP_CHECK(FromRange.mark_count() == 1);
    RTCPP_CHECK(FromCount.mark_count() == 1 && std::regex_match("abc", FromCount));
    RTCPP_CHECK(std::regex_match("ab", FromList));
    RTCPP_CHECK(std::regex_match("abc", Deduced));
    RTCPP_CHECK(FromString.flags() == std::regex::ECMAScript);

    std::regex Assigned;
    Assigned = "x+";
    RTCPP_CHECK(std::regex_match("xx", Assigned));
    Assigned = Pattern;
    RTCPP_CHECK(std::regex_match("abc", Assigned));
    Assigned.assign("y", std::regex::icase);
    RTCPP_CHECK(std::regex_match("Y", Assigned));
    RTCPP_CHECK((Assigned.flags() & std::regex::icase) != 0);

    std::regex Moved = std::move(Assigned);
    RTCPP_CHECK(std::regex_match("Y", Moved));
    std::regex Copied = Moved;
    RTCPP_CHECK(std::regex_match("y", Copied));
    Copied.swap(FromString);
    RTCPP_CHECK(std::regex_match("abc", Copied));
    RTCPP_CHECK(std::regex_match("y", FromString));

    /* A failed assign leaves the old pattern */
    try
    {
        Copied.assign("(");
    }
    catch (const std::regex_error &)
    {
    }
    RTCPP_CHECK(std::regex_match("abc", Copied));

    std::regex Optimized("a+b", std::regex::optimize | std::regex::ECMAScript);
    RTCPP_CHECK(std::regex_match("aab", Optimized));

    std::smatch Fresh;
    RTCPP_CHECK(!Fresh.ready() && Fresh.empty() && Fresh.size() == 0);
    std::ssub_match Blank;
    RTCPP_CHECK(!Blank.matched && Blank.length() == 0 && Blank.str().empty());

    const std::wstring Wide = L"x;y;z";
    const std::wregex Semi(L";");
    std::vector<std::wstring> Parts;
    for (std::wsregex_token_iterator Scan(Wide.begin(), Wide.end(), Semi, -1), Done; Scan != Done; ++Scan)
        Parts.push_back(Scan->str());
    RTCPP_CHECK(Parts.size() == 3 && Parts[2] == L"z");

    RTCPP_CHECK((rc::icase | rc::nosubs) != 0);
    RTCPP_CHECK((rc::match_not_bol & ~rc::match_not_bol) == 0);
    rc::syntax_option_type Options = rc::ECMAScript;
    Options |= rc::icase;
    RTCPP_CHECK((Options & rc::icase) == rc::icase);
}
