/*
 * PROJECT:     ReactOS C++ Standard Library
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     Tests for <filesystem>
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#include <filesystem>
#include <locale>
#include <sstream>
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>
#include "rtcpptest.h"

namespace fs = std::filesystem;

namespace
{
    unsigned FsTempCounter;

    /* A fresh directory under the temp path, removed with everything in it at scope exit */
    class FsTempDir
    {
    public:
        FsTempDir()
        {
            const long long Ticks = std::chrono::steady_clock::now().time_since_epoch().count();
            std::wstring Name = L"rtcpp_fs_";

            Name += std::to_wstring(Ticks);
            Name += L'_';
            Name += std::to_wstring(++FsTempCounter);
            Root = fs::temp_directory_path() / Name;
            fs::create_directories(Root);
        }

        FsTempDir(const FsTempDir &) = delete;
        FsTempDir &operator=(const FsTempDir &) = delete;

        ~FsTempDir()
        {
            std::error_code Code;

            fs::permissions(Root / L"ro.txt", fs::perms::all, Code);
            fs::remove_all(Root, Code);
        }

        fs::path Root;
    };

    bool
    FsWriteFile(
        const fs::path &Where,
        const char *Text)
    {
        FILE *File = _wfopen(Where.c_str(), L"wb");

        if (!File)
            return false;
        fwrite(Text, 1, strlen(Text), File);
        fclose(File);
        return true;
    }

    std::vector<std::wstring>
    FsElements(
        const fs::path &Where)
    {
        std::vector<std::wstring> Result;

        for (const fs::path &Element : Where)
            Result.push_back(Element.native());
        return Result;
    }

    std::vector<std::wstring>
    FsElementsBackward(
        const fs::path &Where)
    {
        std::vector<std::wstring> Result;
        auto Iter = Where.end();

        while (Iter != Where.begin())
        {
            --Iter;
            Result.insert(Result.begin(), Iter->native());
        }
        return Result;
    }

    struct FS_DECOMPOSE_CASE
    {
        const wchar_t *Path;
        const wchar_t *RootName;
        const wchar_t *RootDirectory;
        const wchar_t *RootPath;
        const wchar_t *RelativePath;
        const wchar_t *ParentPath;
        const wchar_t *Filename;
        const wchar_t *Stem;
        const wchar_t *Extension;
    };

    const FS_DECOMPOSE_CASE FsDecomposeCases[] = {
        { L"", L"", L"", L"", L"", L"", L"", L"", L"" },
        { L"C:\\a\\b.txt", L"C:", L"\\", L"C:\\", L"a\\b.txt", L"C:\\a", L"b.txt", L"b", L".txt" },
        { L"C:a", L"C:", L"", L"C:", L"a", L"C:", L"a", L"a", L"" },
        { L"C:", L"C:", L"", L"C:", L"", L"C:", L"", L"", L"" },
        { L"C:\\", L"C:", L"\\", L"C:\\", L"", L"C:\\", L"", L"", L"" },
        { L"/", L"", L"/", L"/", L"", L"/", L"", L"", L"" },
        { L"/a", L"", L"/", L"/", L"a", L"/", L"a", L"a", L"" },
        { L"//server/share/x", L"//server", L"/", L"//server/", L"share/x", L"//server/share", L"x", L"x", L"" },
        { L"a/b/", L"", L"", L"", L"a/b/", L"a/b", L"", L"", L"" },
        { L"a//b", L"", L"", L"", L"a//b", L"a", L"b", L"b", L"" },
        { L"a/..", L"", L"", L"", L"a/..", L"a", L"..", L"..", L"" },
        { L"a/.", L"", L"", L"", L"a/.", L"a", L".", L".", L"" },
        { L".profile", L"", L"", L"", L".profile", L"", L".profile", L".profile", L"" },
        { L"a.tar.gz", L"", L"", L"", L"a.tar.gz", L"", L"a.tar.gz", L"a.tar", L".gz" },
        { L"a.", L"", L"", L"", L"a.", L"", L"a.", L"a", L"." },
        { L"\\\\?\\C:\\x", L"\\\\?\\C:", L"\\", L"\\\\?\\C:\\", L"x", L"\\\\?\\C:\\", L"x", L"x", L"" },
        { L"///a", L"", L"/", L"/", L"a", L"///", L"a", L"a", L"" },
        { L"C:\\\\a", L"C:", L"\\", L"C:\\", L"a", L"C:\\\\", L"a", L"a", L"" },
    };
}

RTCPP_TEST(filesystem_path_decompose)
{
    for (const FS_DECOMPOSE_CASE &Case : FsDecomposeCases)
    {
        const fs::path Where(Case.Path);

        RTCPP_CHECK(Where.root_name().native() == Case.RootName);
        RTCPP_CHECK(Where.root_directory().native() == Case.RootDirectory);
        RTCPP_CHECK(Where.root_path().native() == Case.RootPath);
        RTCPP_CHECK(Where.relative_path().native() == Case.RelativePath);
        RTCPP_CHECK(Where.parent_path().native() == Case.ParentPath);
        RTCPP_CHECK(Where.filename().native() == Case.Filename);
        RTCPP_CHECK(Where.stem().native() == Case.Stem);
        RTCPP_CHECK(Where.extension().native() == Case.Extension);
        RTCPP_CHECK(Where.has_root_name() == (*Case.RootName != 0));
        RTCPP_CHECK(Where.has_filename() == (*Case.Filename != 0));
        RTCPP_CHECK(Where.has_relative_path() == (*Case.RelativePath != 0));
        RTCPP_CHECK(Where.has_extension() == (*Case.Extension != 0));
    }

    RTCPP_CHECK(fs::path(L"C:\\a").is_absolute());
    RTCPP_CHECK(!fs::path(L"\\a").is_absolute());
    RTCPP_CHECK(fs::path(L"C:a").is_relative());
    RTCPP_CHECK(fs::path(L"//server/share").is_absolute());
    RTCPP_CHECK(fs::path(L"a").parent_path().empty());
    RTCPP_CHECK(!fs::path(L"a").has_parent_path());
    RTCPP_CHECK(fs::path(L"a/b").has_parent_path());
}

RTCPP_TEST(filesystem_path_iterate)
{
    using Names = std::vector<std::wstring>;

    RTCPP_CHECK(FsElements(L"C:\\a\\\\b\\") == (Names{ L"C:", L"\\", L"a", L"b", L"" }));
    RTCPP_CHECK(FsElementsBackward(L"C:\\a\\\\b\\") == (Names{ L"C:", L"\\", L"a", L"b", L"" }));
    RTCPP_CHECK(FsElements(L"/a") == (Names{ L"/", L"a" }));
    RTCPP_CHECK(FsElementsBackward(L"/a") == (Names{ L"/", L"a" }));
    RTCPP_CHECK(FsElements(L"a/b") == (Names{ L"a", L"b" }));
    RTCPP_CHECK(FsElements(L"C:a") == (Names{ L"C:", L"a" }));
    RTCPP_CHECK(FsElementsBackward(L"C:a") == (Names{ L"C:", L"a" }));
    RTCPP_CHECK(FsElements(L"//server/share") == (Names{ L"//server", L"/", L"share" }));
    RTCPP_CHECK(FsElementsBackward(L"//server/share/") == (Names{ L"//server", L"/", L"share", L"" }));
    RTCPP_CHECK(FsElements(L"").empty());
    RTCPP_CHECK(FsElements(L"C:\\") == (Names{ L"C:", L"\\" }));
    RTCPP_CHECK(FsElementsBackward(L"C:\\") == (Names{ L"C:", L"\\" }));

    const fs::path Where(L"a/b/c");
    auto Iter = Where.begin();
    RTCPP_CHECK(*Iter++ == L"a");
    RTCPP_CHECK(Iter->native() == L"b");
    RTCPP_CHECK(*--Where.end() == L"c");
    static_assert(std::bidirectional_iterator<fs::path::iterator>);
}

RTCPP_TEST(filesystem_path_lexical)
{
    RTCPP_CHECK(fs::path(L"foo/./bar/..").lexically_normal().native() == L"foo\\");
    RTCPP_CHECK(fs::path(L"foo/.///bar/../").lexically_normal().native() == L"foo\\");
    RTCPP_CHECK(fs::path(L"a/../..").lexically_normal().native() == L"..");
    RTCPP_CHECK(fs::path(L"/../a").lexically_normal().native() == L"\\a");
    RTCPP_CHECK(fs::path(L"C:/a/./b/../c").lexically_normal().native() == L"C:\\a\\c");
    RTCPP_CHECK(fs::path(L"./").lexically_normal().native() == L".");
    RTCPP_CHECK(fs::path(L"").lexically_normal().native() == L"");
    RTCPP_CHECK(fs::path(L"../").lexically_normal().native() == L"..");
    RTCPP_CHECK(fs::path(L"a/..").lexically_normal().native() == L".");
    RTCPP_CHECK(fs::path(L"//server/share/../x").lexically_normal().native() == L"\\\\server\\x");
    RTCPP_CHECK(fs::path(L"a/b/../../../c").lexically_normal().native() == L"..\\c");

    RTCPP_CHECK(fs::path(L"/a/d").lexically_relative(L"/a/b/c").native() == L"..\\..\\d");
    RTCPP_CHECK(fs::path(L"/a/b/c").lexically_relative(L"/a/d").native() == L"..\\b\\c");
    RTCPP_CHECK(fs::path(L"a/b/c").lexically_relative(L"a").native() == L"b\\c");
    RTCPP_CHECK(fs::path(L"a/b/c").lexically_relative(L"a/b/c/x/y").native() == L"..\\..");
    RTCPP_CHECK(fs::path(L"a/b/c").lexically_relative(L"a/b/c").native() == L".");
    RTCPP_CHECK(fs::path(L"a/b").lexically_relative(L"c/d").native() == L"..\\..\\a\\b");
    RTCPP_CHECK(fs::path(L"C:\\a").lexically_relative(L"D:\\a").empty());
    RTCPP_CHECK(fs::path(L"a").lexically_relative(L"/a").empty());
    RTCPP_CHECK(fs::path(L"a/b").lexically_relative(L"a/b/..").empty());
    RTCPP_CHECK(fs::path(L"C:\\a").lexically_proximate(L"D:\\b").native() == L"C:\\a");
    RTCPP_CHECK(fs::path(L"C:\\a\\b").lexically_proximate(L"C:\\a").native() == L"b");
}

RTCPP_TEST(filesystem_path_append_concat)
{
    RTCPP_CHECK((fs::path(L"foo") / L"bar").native() == L"foo\\bar");
    RTCPP_CHECK((fs::path(L"foo") / L"/bar").native() == L"/bar");
    RTCPP_CHECK((fs::path(L"foo") / L"C:/bar").native() == L"C:/bar");
    RTCPP_CHECK((fs::path(L"foo") / L"C:").native() == L"C:");
    RTCPP_CHECK((fs::path(L"C:") / L"").native() == L"C:");
    RTCPP_CHECK((fs::path(L"C:foo") / L"/bar").native() == L"C:/bar");
    RTCPP_CHECK((fs::path(L"C:foo") / L"C:bar").native() == L"C:foo\\bar");
    RTCPP_CHECK((fs::path(L"C:\\x") / L"D:y").native() == L"D:y");
    RTCPP_CHECK((fs::path(L"foo/") / L"bar").native() == L"foo/bar");
    RTCPP_CHECK((fs::path(L"foo") / L"").native() == L"foo\\");
    RTCPP_CHECK((fs::path(L"//host") / L"foo").native() == L"//host\\foo");
    RTCPP_CHECK((fs::path(L"//host/") / L"foo").native() == L"//host/foo");
    RTCPP_CHECK((fs::path("a") / "b" / std::string("c")).native() == L"a\\b\\c");

    fs::path Where(L"foo");
    Where += L"bar";
    Where += L'x';
    Where += 'y';
    Where += std::string_view("z");
    Where += fs::path(L".q");
    Where.concat(std::u8string(u8"!"));
    RTCPP_CHECK(Where.native() == L"foobarxyz.q!");

    fs::path Appended(L"a");
    Appended.append(std::wstring(L"b"));
    const char Tail[] = "cd";
    Appended.append(Tail, Tail + 1);
    RTCPP_CHECK(Appended.native() == L"a\\b\\c");

    fs::path Assigned;
    Assigned = "x/y";
    RTCPP_CHECK(Assigned.native() == L"x/y");
    Assigned.assign(std::wstring(L"q"));
    RTCPP_CHECK(Assigned.native() == L"q");
    Assigned = std::wstring(L"moved");
    RTCPP_CHECK(Assigned.native() == L"moved");
}

RTCPP_TEST(filesystem_path_modifiers)
{
    RTCPP_CHECK(fs::path(L"a/b.txt").replace_extension(L"md").native() == L"a/b.md");
    RTCPP_CHECK(fs::path(L"a/b.txt").replace_extension().native() == L"a/b");
    RTCPP_CHECK(fs::path(L"a/b").replace_extension(L".x").native() == L"a/b.x");
    RTCPP_CHECK(fs::path(L"a/.profile").replace_extension(L"x").native() == L"a/.profile.x");
    RTCPP_CHECK(fs::path(L"a/b").replace_filename(L"c").native() == L"a/c");
    RTCPP_CHECK(fs::path(L"a/").replace_filename(L"c").native() == L"a/c");
    RTCPP_CHECK(fs::path(L"a/b").remove_filename().native() == L"a/");
    RTCPP_CHECK(fs::path(L"/").remove_filename().native() == L"/");
    RTCPP_CHECK(fs::path(L"a").remove_filename().native() == L"");
    RTCPP_CHECK(fs::path(L"a/b/c").make_preferred().native() == L"a\\b\\c");

    fs::path Left(L"left");
    fs::path Right(L"right");
    swap(Left, Right);
    RTCPP_CHECK(Left.native() == L"right" && Right.native() == L"left");
    Left.clear();
    RTCPP_CHECK(Left.empty());
}

RTCPP_TEST(filesystem_path_convert)
{
    const fs::path Accented(u8"\u00e9t\u00e9");
    RTCPP_CHECK(Accented.wstring() == L"\u00e9t\u00e9");
    RTCPP_CHECK(Accented.u8string() == u8"\u00e9t\u00e9");
    RTCPP_CHECK(Accented.u16string() == u"\u00e9t\u00e9");
    RTCPP_CHECK(Accented.u32string() == U"\u00e9t\u00e9");

    const fs::path Emoji(U"x\U0001F600");
    RTCPP_CHECK(Emoji.native() == L"x\xD83D\xDE00");
    RTCPP_CHECK(Emoji.u32string() == U"x\U0001F600");
    RTCPP_CHECK(Emoji.u8string() == u8"x\U0001F600");
    RTCPP_CHECK(fs::path(u"\xD83D\xDE00").native() == L"\xD83D\xDE00");

    RTCPP_CHECK(fs::path("abc/def").string() == "abc/def");
    RTCPP_CHECK(fs::path(L"a\\b").generic_string() == "a/b");
    RTCPP_CHECK(fs::path(L"a\\b").generic_wstring() == L"a/b");
    RTCPP_CHECK(fs::path(L"a\\b").generic_u8string() == u8"a/b");
    RTCPP_CHECK(fs::path(L"a\\b").generic_u16string() == u"a/b");
    RTCPP_CHECK(fs::path(L"a\\b").generic_u32string() == U"a/b");
    RTCPP_CHECK(fs::path(L"q").string<char8_t>() == u8"q");
    RTCPP_CHECK(fs::path(L"q").generic_string<wchar_t>() == L"q");
    RTCPP_CHECK(static_cast<std::wstring>(fs::path(L"cast")) == L"cast");
    RTCPP_CHECK(std::wstring(fs::path(L"cs").c_str()) == L"cs");

    /* Bad UTF-8 decodes to U+FFFD instead of failing */
    const char8_t Bad[] = { u8'a', 0xFF, u8'b', 0 };
    RTCPP_CHECK(fs::path(Bad).native() == L"a\xFFFD" L"b");

    const std::string Narrow = "range";
    RTCPP_CHECK(fs::path(Narrow.begin(), Narrow.end()).native() == L"range");
    const std::u32string Wide32 = U"r32";
    RTCPP_CHECK(fs::path(Wide32.begin(), Wide32.end()).native() == L"r32");

#pragma warning(push)
#pragma warning(disable : 4996)
    RTCPP_CHECK(fs::u8path("\xC3\xA9").native() == L"\u00e9");
    const std::string Utf8 = "\xC3\xA9x";
    RTCPP_CHECK(fs::u8path(Utf8.begin(), Utf8.end()).native() == L"\u00e9x");
#pragma warning(pop)
}

RTCPP_TEST(filesystem_path_compare)
{
    RTCPP_CHECK(fs::path(L"a/b") == fs::path(L"a\\b"));
    RTCPP_CHECK(fs::path(L"a//b") == fs::path(L"a/b"));
    RTCPP_CHECK(fs::path(L"a") < fs::path(L"b"));
    RTCPP_CHECK(fs::path(L"a/b") < fs::path(L"a/c"));
    RTCPP_CHECK(fs::path(L"a/b") < fs::path(L"a/b/c"));
    RTCPP_CHECK(fs::path(L"a") < fs::path(L"a/"));
    RTCPP_CHECK(fs::path(L"/a") > fs::path(L"a"));
    RTCPP_CHECK(fs::path(L"//server/x") == fs::path(L"\\\\server\\x"));
    RTCPP_CHECK(fs::path(L"a") != fs::path(L"A"));
    RTCPP_CHECK(fs::path(L"a/b").compare(std::wstring(L"a\\b")) == 0);
    RTCPP_CHECK(fs::path(L"a/b").compare(L"a/c") < 0);
    RTCPP_CHECK(fs::path(L"b").compare(std::wstring_view(L"a")) > 0);
    RTCPP_CHECK((fs::path(L"a") <=> fs::path(L"b")) == std::strong_ordering::less);

    RTCPP_CHECK(fs::hash_value(fs::path(L"a/b")) == fs::hash_value(fs::path(L"a\\\\b")));
    RTCPP_CHECK(fs::hash_value(fs::path(L"//s/x")) == fs::hash_value(fs::path(L"\\\\s\\x")));
    RTCPP_CHECK(fs::hash_value(fs::path(L"ab")) != fs::hash_value(fs::path(L"a/b")));
}

RTCPP_TEST(filesystem_error_type)
{
    const std::error_code Code = std::make_error_code(std::errc::no_such_file_or_directory);
    const fs::filesystem_error Error("probe", fs::path(L"one"), fs::path(L"two"), Code);

    RTCPP_CHECK(Error.path1().native() == L"one");
    RTCPP_CHECK(Error.path2().native() == L"two");
    RTCPP_CHECK(Error.code() == Code);
    RTCPP_CHECK(std::string(Error.what()).find("probe") != std::string::npos);
    RTCPP_CHECK(std::string(Error.what()).find("one") != std::string::npos);

    const fs::filesystem_error Copy = Error;
    RTCPP_CHECK(Copy.path2().native() == L"two");

    const fs::filesystem_error Single("single", Code);
    RTCPP_CHECK(Single.path1().empty());

    RTCPP_CHECK((fs::perms::owner_read | fs::perms::owner_write) == static_cast<fs::perms>(0600));
    RTCPP_CHECK((fs::perms::all & ~fs::perms::owner_write) == static_cast<fs::perms>(0577));
    fs::copy_options Options = fs::copy_options::recursive;
    Options |= fs::copy_options::skip_existing;
    RTCPP_CHECK((Options & fs::copy_options::skip_existing) != fs::copy_options::none);
    RTCPP_CHECK(fs::file_status(fs::file_type::regular) == fs::file_status(fs::file_type::regular, fs::perms::unknown));
    RTCPP_CHECK(!fs::status_known(fs::file_status()));
    RTCPP_CHECK(fs::is_other(fs::file_status(fs::file_type::socket)));
}

RTCPP_TEST(filesystem_status_and_files)
{
    FsTempDir Temp;
    std::error_code Code;
    const fs::path File = Temp.Root / L"f.txt";
    const fs::path Missing = Temp.Root / L"missing";

    RTCPP_CHECK(fs::is_directory(Temp.Root));
    RTCPP_CHECK(FsWriteFile(File, "hello"));
    RTCPP_CHECK(fs::exists(File));
    RTCPP_CHECK(fs::is_regular_file(File));
    RTCPP_CHECK(!fs::is_directory(File));
    RTCPP_CHECK(fs::file_size(File) == 5);
    RTCPP_CHECK(fs::status(File).permissions() == fs::perms::all);

    const fs::file_status Gone = fs::status(Missing, Code);
    RTCPP_CHECK(Gone.type() == fs::file_type::not_found);
    RTCPP_CHECK(Code == std::errc::no_such_file_or_directory);
    RTCPP_CHECK(!fs::exists(Missing, Code));
    RTCPP_CHECK(!Code);
    RTCPP_CHECK(!fs::exists(Missing));
    RTCPP_CHECK(fs::status(Missing).type() == fs::file_type::not_found);

    RTCPP_CHECK(fs::file_size(Temp.Root, Code) == static_cast<uintmax_t>(-1));
    RTCPP_CHECK(Code == std::errc::is_a_directory);
    RTCPP_CHECK(fs::file_size(Missing, Code) == static_cast<uintmax_t>(-1));
    RTCPP_CHECK(Code == std::errc::no_such_file_or_directory);

    bool Threw = false;
    try
    {
        (void)fs::file_size(Missing);
    }
    catch (const fs::filesystem_error &Error)
    {
        Threw = Error.path1() == Missing && Error.code() == std::errc::no_such_file_or_directory;
    }
    RTCPP_CHECK(Threw);

    fs::resize_file(File, 100);
    RTCPP_CHECK(fs::file_size(File) == 100);
    fs::resize_file(File, 0);
    RTCPP_CHECK(fs::is_empty(File));
    RTCPP_CHECK(fs::is_empty(Temp.Root) == false);
    fs::resize_file(Missing, 1, Code);
    RTCPP_CHECK(Code);

    const fs::file_time_type Before = fs::last_write_time(File);
    const fs::file_time_type Earlier = Before - std::chrono::hours(5);
    fs::last_write_time(File, Earlier);
    RTCPP_CHECK(fs::last_write_time(File) == Earlier);
    RTCPP_CHECK(fs::last_write_time(Missing, Code) == fs::file_time_type::min());
    RTCPP_CHECK(Code);

    const fs::path ReadOnly = Temp.Root / L"ro.txt";
    RTCPP_CHECK(FsWriteFile(ReadOnly, "x"));
    fs::permissions(ReadOnly, fs::perms::owner_write | fs::perms::group_write | fs::perms::others_write, fs::perm_options::remove);
    RTCPP_CHECK((fs::status(ReadOnly).permissions() & fs::perms::owner_write) == fs::perms::none);
    RTCPP_CHECK((fs::status(ReadOnly).permissions() & fs::perms::owner_read) != fs::perms::none);
    fs::permissions(ReadOnly, fs::perms::owner_write, fs::perm_options::add);
    RTCPP_CHECK((fs::status(ReadOnly).permissions() & fs::perms::owner_write) != fs::perms::none);
    fs::permissions(ReadOnly, fs::perms::owner_read, fs::perm_options::replace | fs::perm_options::add, Code);
    RTCPP_CHECK(Code == std::errc::invalid_argument);

    /* remove takes a read-only file too */
    fs::permissions(ReadOnly, fs::perms::owner_read);
    RTCPP_CHECK(fs::remove(ReadOnly));
    RTCPP_CHECK(!fs::exists(ReadOnly));

    RTCPP_CHECK(!fs::remove(Missing));
    RTCPP_CHECK(!fs::remove(Missing, Code));
    RTCPP_CHECK(!Code);
    RTCPP_CHECK(fs::remove(File));
    RTCPP_CHECK(!fs::exists(File));
}

RTCPP_TEST(filesystem_directories)
{
    FsTempDir Temp;
    std::error_code Code;
    const fs::path Deep = Temp.Root / L"a" / L"b" / L"c";

    RTCPP_CHECK(fs::create_directories(Deep));
    RTCPP_CHECK(fs::is_directory(Deep));
    RTCPP_CHECK(!fs::create_directories(Deep));
    RTCPP_CHECK(!fs::create_directory(Deep));
    RTCPP_CHECK(fs::create_directories(Temp.Root / L"x/y/"));
    RTCPP_CHECK(fs::is_directory(Temp.Root / L"x" / L"y"));

    RTCPP_CHECK(!fs::create_directory(Temp.Root / L"none" / L"sub", Code));
    RTCPP_CHECK(Code == std::errc::no_such_file_or_directory);

    RTCPP_CHECK(FsWriteFile(Temp.Root / L"plain", "p"));
    RTCPP_CHECK(!fs::create_directories(Temp.Root / L"plain", Code));
    RTCPP_CHECK(Code);
    RTCPP_CHECK(!fs::create_directories(Temp.Root / L"plain" / L"sub", Code));
    RTCPP_CHECK(Code);

    RTCPP_CHECK(fs::create_directory(Temp.Root / L"copyattr", Temp.Root / L"a"));
    RTCPP_CHECK(fs::is_empty(Temp.Root / L"copyattr"));

    RTCPP_CHECK(FsWriteFile(Deep / L"leaf.txt", "leaf"));
    RTCPP_CHECK(fs::remove_all(Temp.Root / L"a") == 4);
    RTCPP_CHECK(!fs::exists(Temp.Root / L"a"));
    RTCPP_CHECK(fs::remove_all(Temp.Root / L"a") == 0);

    RTCPP_CHECK(!fs::remove(Temp.Root / L"x", Code));
    RTCPP_CHECK(Code);

    const fs::path Old = Temp.Root / L"x";
    const fs::path New = Temp.Root / L"renamed";
    fs::rename(Old, New);
    RTCPP_CHECK(!fs::exists(Old));
    RTCPP_CHECK(fs::is_directory(New / L"y"));

    RTCPP_CHECK(FsWriteFile(Temp.Root / L"r1", "one"));
    RTCPP_CHECK(FsWriteFile(Temp.Root / L"r2", "second"));
    fs::rename(Temp.Root / L"r1", Temp.Root / L"r2");
    RTCPP_CHECK(fs::file_size(Temp.Root / L"r2") == 3);
    fs::rename(Temp.Root / L"r1", Temp.Root / L"r3", Code);
    RTCPP_CHECK(Code == std::errc::no_such_file_or_directory);
}

RTCPP_TEST(filesystem_copy)
{
    FsTempDir Temp;
    std::error_code Code;
    const fs::path Source = Temp.Root / L"src.txt";
    const fs::path Target = Temp.Root / L"dst.txt";

    RTCPP_CHECK(FsWriteFile(Source, "abc"));
    RTCPP_CHECK(fs::copy_file(Source, Target));
    RTCPP_CHECK(fs::file_size(Target) == 3);

    bool Threw = false;
    try
    {
        fs::copy_file(Source, Target);
    }
    catch (const fs::filesystem_error &Error)
    {
        Threw = Error.code() == std::errc::file_exists;
    }
    RTCPP_CHECK(Threw);

    RTCPP_CHECK(!fs::copy_file(Source, Target, fs::copy_options::skip_existing, Code));
    RTCPP_CHECK(!Code);
    RTCPP_CHECK(FsWriteFile(Source, "abcdef"));
    RTCPP_CHECK(fs::copy_file(Source, Target, fs::copy_options::overwrite_existing));
    RTCPP_CHECK(fs::file_size(Target) == 6);

    fs::last_write_time(Target, fs::last_write_time(Source) + std::chrono::hours(1));
    RTCPP_CHECK(!fs::copy_file(Source, Target, fs::copy_options::update_existing));
    fs::last_write_time(Target, fs::last_write_time(Source) - std::chrono::hours(1));
    RTCPP_CHECK(fs::copy_file(Source, Target, fs::copy_options::update_existing));

    RTCPP_CHECK(!fs::copy_file(Temp.Root, Temp.Root / L"dircopy", Code));
    RTCPP_CHECK(Code);
    RTCPP_CHECK(!fs::copy_file(Temp.Root / L"missing", Target, Code));
    RTCPP_CHECK(Code == std::errc::no_such_file_or_directory);

    /* A tree: tree/one.txt, tree/sub/two.txt */
    const fs::path Tree = Temp.Root / L"tree";
    fs::create_directories(Tree / L"sub");
    RTCPP_CHECK(FsWriteFile(Tree / L"one.txt", "1"));
    RTCPP_CHECK(FsWriteFile(Tree / L"sub" / L"two.txt", "22"));

    fs::copy(Tree, Temp.Root / L"shallow");
    RTCPP_CHECK(fs::exists(Temp.Root / L"shallow" / L"one.txt"));
    /* The nested call carries an option bit, so subdirectories are left out */
    RTCPP_CHECK(!fs::exists(Temp.Root / L"shallow" / L"sub"));

    fs::copy(Tree, Temp.Root / L"deep", fs::copy_options::recursive);
    RTCPP_CHECK(fs::file_size(Temp.Root / L"deep" / L"sub" / L"two.txt") == 2);

    fs::copy(Tree, Temp.Root / L"dirsonly", fs::copy_options::recursive | fs::copy_options::directories_only);
    RTCPP_CHECK(fs::is_directory(Temp.Root / L"dirsonly" / L"sub"));
    RTCPP_CHECK(!fs::exists(Temp.Root / L"dirsonly" / L"one.txt"));

    fs::copy(Source, Tree / L"sub");
    RTCPP_CHECK(fs::exists(Tree / L"sub" / L"src.txt"));

    fs::copy(Source, Temp.Root / L"hard", fs::copy_options::create_hard_links);
    RTCPP_CHECK(fs::equivalent(Source, Temp.Root / L"hard"));
    RTCPP_CHECK(fs::hard_link_count(Source) == 2);

    fs::copy(Temp.Root / L"missing", Temp.Root / L"x", Code);
    RTCPP_CHECK(Code);
    fs::copy(Tree, Source, Code);
    RTCPP_CHECK(Code);
}

RTCPP_TEST(filesystem_links_and_identity)
{
    FsTempDir Temp;
    std::error_code Code;
    const fs::path File = Temp.Root / L"file.txt";
    const fs::path Other = Temp.Root / L"other.txt";

    RTCPP_CHECK(FsWriteFile(File, "data"));
    RTCPP_CHECK(FsWriteFile(Other, "data"));
    RTCPP_CHECK(fs::equivalent(File, File));
    RTCPP_CHECK(!fs::equivalent(File, Other));
    RTCPP_CHECK(fs::equivalent(Temp.Root / L"." / L"file.txt", File));
    RTCPP_CHECK(!fs::equivalent(File, Temp.Root / L"missing", Code));
    RTCPP_CHECK(Code);

    RTCPP_CHECK(fs::hard_link_count(File) == 1);
    fs::create_hard_link(File, Temp.Root / L"hard.txt");
    RTCPP_CHECK(fs::hard_link_count(File) == 2);
    RTCPP_CHECK(fs::equivalent(File, Temp.Root / L"hard.txt"));

    /* Symbolic links need a privilege or developer mode, and may be missing on ReactOS */
    const fs::path Link = Temp.Root / L"link.txt";
    fs::create_symlink(File, Link, Code);
    if (!Code)
    {
        RTCPP_CHECK(fs::is_symlink(Link));
        RTCPP_CHECK(fs::is_regular_file(Link));
        RTCPP_CHECK(fs::symlink_status(Link).type() == fs::file_type::symlink);
        RTCPP_CHECK(fs::read_symlink(Link) == File);
        RTCPP_CHECK(fs::file_size(Link) == 4);
        RTCPP_CHECK(fs::equivalent(Link, File));
        RTCPP_CHECK(fs::canonical(Link) == fs::canonical(File));

        fs::copy_symlink(Link, Temp.Root / L"link2.txt");
        RTCPP_CHECK(fs::read_symlink(Temp.Root / L"link2.txt") == File);

        const fs::path DirLink = Temp.Root / L"dirlink";
        fs::create_directory_symlink(Temp.Root, DirLink);
        RTCPP_CHECK(fs::is_symlink(DirLink));
        RTCPP_CHECK(fs::is_directory(DirLink));

        RTCPP_CHECK(fs::remove(Link));
        RTCPP_CHECK(fs::remove(DirLink));
        RTCPP_CHECK(fs::exists(File));
        RTCPP_CHECK(fs::is_directory(Temp.Root));
    }
    else
    {
        RTCPP_CHECK(Code.value() == 1314 || Code == std::errc::function_not_supported || Code == std::errc::permission_denied);
    }

    (void)fs::read_symlink(File, Code);
    RTCPP_CHECK(Code);
}

RTCPP_TEST(filesystem_paths_resolved)
{
    FsTempDir Temp;
    std::error_code Code;

    fs::create_directories(Temp.Root / L"a" / L"b");
    const fs::path Base = fs::canonical(Temp.Root);
    RTCPP_CHECK(Base.is_absolute());
    RTCPP_CHECK(fs::canonical(Temp.Root / L"a/./b/..") == Base / L"a");
    RTCPP_CHECK(fs::canonical(Temp.Root / L"a\\b\\") == Base / L"a" / L"b");
    RTCPP_CHECK(fs::canonical(Temp.Root / L"nope", Code).empty());
    RTCPP_CHECK(Code == std::errc::no_such_file_or_directory);

    RTCPP_CHECK(fs::weakly_canonical(Temp.Root / L"a/nope/../x") == Base / L"a" / L"x");
    RTCPP_CHECK(fs::weakly_canonical(Temp.Root / L"a/b") == Base / L"a" / L"b");
    RTCPP_CHECK(fs::weakly_canonical(L"nope_rtcpp/x/../y").native() == L"nope_rtcpp\\y");

    RTCPP_CHECK(fs::relative(Temp.Root / L"a/b", Temp.Root).native() == L"a\\b");
    RTCPP_CHECK(fs::relative(Temp.Root, Temp.Root / L"a/b").native() == L"..\\..");
    RTCPP_CHECK(fs::proximate(Temp.Root / L"a", Temp.Root / L"a").native() == L".");

    const fs::path Saved = fs::current_path();
    fs::current_path(Temp.Root);
    RTCPP_CHECK(fs::equivalent(fs::current_path(), Temp.Root));
    RTCPP_CHECK(fs::absolute(L"q") == fs::current_path() / L"q");
    RTCPP_CHECK(fs::relative(L"a/b").native() == L"a\\b");
    RTCPP_CHECK(fs::proximate(L"a").native() == L"a");
    RTCPP_CHECK(fs::is_directory(L"a"));
    fs::current_path(Saved);
    RTCPP_CHECK(fs::current_path() == Saved);
    fs::current_path(Temp.Root / L"nope", Code);
    RTCPP_CHECK(Code);

    RTCPP_CHECK(fs::absolute(fs::path()).empty());
    RTCPP_CHECK(fs::absolute(L"C:\\x\\..\\y") == fs::path(L"C:\\y"));

    const fs::space_info Space = fs::space(Temp.Root);
    RTCPP_CHECK(Space.capacity > 0);
    RTCPP_CHECK(Space.available <= Space.capacity);
    RTCPP_CHECK(Space.free <= Space.capacity);
    RTCPP_CHECK(fs::space(Temp.Root / L"nope", Code).capacity == static_cast<uintmax_t>(-1));
    RTCPP_CHECK(Code);

    const fs::path TempDir = fs::temp_directory_path();
    RTCPP_CHECK(fs::is_directory(TempDir));
    RTCPP_CHECK(TempDir.has_filename());
}

RTCPP_TEST(filesystem_iterators)
{
    FsTempDir Temp;
    std::error_code Code;

    /* a.txt, b/, b/c.txt, b/d/, b/d/e.txt, f/ */
    fs::create_directories(Temp.Root / L"b" / L"d");
    fs::create_directory(Temp.Root / L"f");
    RTCPP_CHECK(FsWriteFile(Temp.Root / L"a.txt", "aa"));
    RTCPP_CHECK(FsWriteFile(Temp.Root / L"b" / L"c.txt", "c"));
    RTCPP_CHECK(FsWriteFile(Temp.Root / L"b" / L"d" / L"e.txt", "eee"));

    std::vector<std::wstring> Names;
    for (const fs::directory_entry &Entry : fs::directory_iterator(Temp.Root))
        Names.push_back(Entry.path().filename().native());
    std::sort(Names.begin(), Names.end());
    RTCPP_CHECK(Names == (std::vector<std::wstring>{ L"a.txt", L"b", L"f" }));

    fs::directory_iterator Iter(Temp.Root);
    RTCPP_CHECK(Iter != fs::directory_iterator());
    RTCPP_CHECK(!(Iter == std::default_sentinel));
    for (; Iter != fs::end(Iter); ++Iter)
    {
        if (Iter->path().filename() == L"a.txt")
        {
            RTCPP_CHECK(Iter->is_regular_file());
            RTCPP_CHECK(Iter->file_size() == 2);
            RTCPP_CHECK(Iter->exists());
            RTCPP_CHECK(!Iter->is_symlink());
            RTCPP_CHECK(Iter->hard_link_count() == 1);
            RTCPP_CHECK(Iter->last_write_time() == fs::last_write_time(Iter->path()));
        }
        else
        {
            RTCPP_CHECK(Iter->is_directory());
        }
    }

    RTCPP_CHECK(fs::directory_iterator(Temp.Root / L"f") == fs::directory_iterator());

    const fs::directory_iterator Missing(Temp.Root / L"missing", Code);
    RTCPP_CHECK(Code);
    RTCPP_CHECK(Missing == fs::directory_iterator());

    bool Threw = false;
    try
    {
        fs::directory_iterator Bad(Temp.Root / L"missing");
    }
    catch (const fs::filesystem_error &)
    {
        Threw = true;
    }
    RTCPP_CHECK(Threw);

    std::vector<std::wstring> All;
    int MaxDepth = 0;
    for (fs::recursive_directory_iterator Walk(Temp.Root), End; Walk != End; ++Walk)
    {
        All.push_back(Walk->path().lexically_relative(Temp.Root).native());
        MaxDepth = Walk.depth() > MaxDepth ? Walk.depth() : MaxDepth;
    }
    std::sort(All.begin(), All.end());
    RTCPP_CHECK(All == (std::vector<std::wstring>{ L"a.txt", L"b", L"b\\c.txt", L"b\\d", L"b\\d\\e.txt", L"f" }));
    RTCPP_CHECK(MaxDepth == 2);

    /* Skip the contents of b */
    std::vector<std::wstring> Pruned;
    for (fs::recursive_directory_iterator Walk(Temp.Root); Walk != fs::recursive_directory_iterator(); ++Walk)
    {
        Pruned.push_back(Walk->path().filename().native());
        if (Walk->path().filename() == L"b")
            Walk.disable_recursion_pending();
    }
    std::sort(Pruned.begin(), Pruned.end());
    RTCPP_CHECK(Pruned == (std::vector<std::wstring>{ L"a.txt", L"b", L"f" }));

    /* pop leaves the current directory and moves on in the parent */
    int Seen = 0;
    for (fs::recursive_directory_iterator Walk(Temp.Root, fs::directory_options::none); Walk != fs::recursive_directory_iterator();)
    {
        ++Seen;
        RTCPP_CHECK(Walk.recursion_pending());
        RTCPP_CHECK(Walk.options() == fs::directory_options::none);
        if (Walk.depth() == 1)
            Walk.pop();
        else
            Walk.increment(Code);
    }
    RTCPP_CHECK(Seen == 4);

    const fs::recursive_directory_iterator Empty(Temp.Root / L"missing", Code);
    RTCPP_CHECK(Code);
    RTCPP_CHECK(Empty == fs::recursive_directory_iterator());

    static_assert(std::input_iterator<fs::directory_iterator>);
    static_assert(std::input_iterator<fs::recursive_directory_iterator>);
    static_assert(std::ranges::borrowed_range<fs::directory_iterator>);
    static_assert(std::ranges::view<fs::recursive_directory_iterator>);
}

RTCPP_TEST(filesystem_directory_entry)
{
    FsTempDir Temp;
    std::error_code Code;
    const fs::path File = Temp.Root / L"entry.txt";

    RTCPP_CHECK(FsWriteFile(File, "1234"));
    fs::directory_entry Entry(File);
    RTCPP_CHECK(Entry.exists());
    RTCPP_CHECK(Entry.is_regular_file());
    RTCPP_CHECK(!Entry.is_directory(Code));
    RTCPP_CHECK(!Code);
    RTCPP_CHECK(Entry.file_size() == 4);
    RTCPP_CHECK(Entry.path() == File);
    RTCPP_CHECK(static_cast<const fs::path &>(Entry) == File);
    RTCPP_CHECK(Entry.status().type() == fs::file_type::regular);
    RTCPP_CHECK(Entry.symlink_status().type() == fs::file_type::regular);

    /* The cache holds until refresh */
    RTCPP_CHECK(FsWriteFile(File, "123456"));
    RTCPP_CHECK(Entry.file_size() == 4);
    Entry.refresh();
    RTCPP_CHECK(Entry.file_size() == 6);

    Entry.replace_filename(L"missing.txt");
    RTCPP_CHECK(!Entry.exists());
    RTCPP_CHECK(!Entry.exists(Code));
    RTCPP_CHECK(!Code);
    RTCPP_CHECK(Entry.status(Code).type() == fs::file_type::not_found);
    RTCPP_CHECK(Code);

    Entry.assign(Temp.Root);
    RTCPP_CHECK(Entry.is_directory());

    const fs::directory_entry Left(Temp.Root / L"a");
    const fs::directory_entry Right(Temp.Root / L"b");
    RTCPP_CHECK(Left < Right);
    RTCPP_CHECK(Left != Right);
    RTCPP_CHECK(fs::directory_entry() == fs::directory_entry());
}

RTCPP_TEST(filesystem_junction)
{
    FsTempDir Temp;
    std::error_code Code;
    const fs::path Target = Temp.Root / L"target";
    const fs::path Junction = Temp.Root / L"junction";

    fs::create_directory(Target);
    RTCPP_CHECK(FsWriteFile(Target / L"inside.txt", "in"));

    /* Junctions need no privilege; skip when this cmd cannot make them */
    std::wstring Command = L"mklink /J \"" + Junction.native() + L"\" \"" + Target.native() + L"\" >nul 2>&1";
    if (_wsystem(Command.c_str()) != 0 || !fs::exists(Junction))
        return;

    RTCPP_CHECK(fs::symlink_status(Junction).type() == fs::file_type::junction);
    RTCPP_CHECK(fs::is_directory(Junction));
    RTCPP_CHECK(!fs::is_symlink(Junction));
    RTCPP_CHECK(fs::equivalent(fs::read_symlink(Junction), Target));
    RTCPP_CHECK(fs::equivalent(Junction, Target));
    RTCPP_CHECK(fs::exists(Junction / L"inside.txt"));

    int Plain = 0;
    for (fs::recursive_directory_iterator Walk(Temp.Root), End; Walk != End; ++Walk)
        ++Plain;
    RTCPP_CHECK(Plain == 3);

    int Followed = 0;
    for (fs::recursive_directory_iterator Walk(Temp.Root, fs::directory_options::follow_directory_symlink), End; Walk != End; ++Walk)
        ++Followed;
    RTCPP_CHECK(Followed == 4);

    for (const fs::directory_entry &Entry : fs::directory_iterator(Temp.Root))
    {
        if (Entry.path().filename() == L"junction")
        {
            RTCPP_CHECK(Entry.is_directory());
            RTCPP_CHECK(Entry.symlink_status().type() == fs::file_type::junction);
        }
    }

    RTCPP_CHECK(fs::remove(Junction));
    RTCPP_CHECK(!fs::exists(Junction));
    RTCPP_CHECK(fs::exists(Target / L"inside.txt"));

    /* remove_all takes the junction away without walking into the target */
    _wsystem(Command.c_str());
    RTCPP_CHECK(fs::remove_all(Junction, Code) == 1);
    RTCPP_CHECK(!Code);
    RTCPP_CHECK(fs::exists(Target / L"inside.txt"));
}


RTCPP_TEST(filesystem_path_streams)
{
    std::ostringstream Out;
    Out << fs::path(L"a\\b \"c\"");
    RTCPP_CHECK(Out.str() == "\"a\\\\b \\\"c\\\"\"");

    std::wostringstream WideOut;
    WideOut << fs::path(L"x y");
    RTCPP_CHECK(WideOut.str() == L"\"x y\"");

    std::istringstream In("  \"with space\\\\x\" plain");
    fs::path First;
    fs::path Second;
    In >> First >> Second;
    RTCPP_CHECK(First.native() == L"with space\\x");
    RTCPP_CHECK(Second.native() == L"plain");

    std::ostringstream EntryOut;
    EntryOut << fs::directory_entry(fs::path(L"q"));
    RTCPP_CHECK(EntryOut.str() == "\"q\"");

    const std::string Narrow = "loc/name";
    RTCPP_CHECK(fs::path(Narrow, std::locale::classic()).native() == L"loc/name");
    RTCPP_CHECK(fs::path(Narrow.begin(), Narrow.end(), std::locale::classic()).native() == L"loc/name");
    RTCPP_CHECK(fs::path(L"wide", std::locale::classic()).native() == L"wide");
}
