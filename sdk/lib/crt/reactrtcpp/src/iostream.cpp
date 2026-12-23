/*
 * PROJECT:     ReactOS C++ Standard Library
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     The standard stream objects, kept in step with C stdio
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#include <iostream>
#include <cstdio>
#include <intrin.h>
#include <io.h>

#define WIN32_LEAN_AND_MEAN
#include <windef.h>
#include <winbase.h>
#include <winnls.h>
#include <wincon.h>

/* Everything here is built in the library segment, ahead of any user initializer */
#pragma warning(disable : 4073)
#pragma init_seg(lib)

namespace
{
    /* Unbuffered: every operation goes straight to the C stream, so printf and cout interleave */
    class RtcppStdioBuf final : public std::streambuf
    {
    public:
        explicit RtcppStdioBuf(
            FILE *Stream) : File(Stream)
        {
        }

    protected:
        int_type
        overflow(
            int_type Char) override
        {
            if (traits_type::eq_int_type(Char, traits_type::eof()))
                return fflush(File) == 0 ? traits_type::not_eof(Char) : traits_type::eof();
            return fputc(traits_type::to_char_type(Char), File) == EOF ? traits_type::eof() : Char;
        }

        std::streamsize
        xsputn(
            const char *Text,
            std::streamsize Count) override
        {
            return static_cast<std::streamsize>(fwrite(Text, 1, static_cast<size_t>(Count), File));
        }

        int_type
        underflow() override
        {
            const int Char = getc(File);

            if (Char == EOF)
                return traits_type::eof();
            ungetc(Char, File);
            return traits_type::to_int_type(static_cast<char>(Char));
        }

        int_type
        uflow() override
        {
            const int Char = getc(File);
            return Char == EOF ? traits_type::eof() : traits_type::to_int_type(static_cast<char>(Char));
        }

        int_type
        pbackfail(
            int_type Char) override
        {
            if (traits_type::eq_int_type(Char, traits_type::eof()))
                return traits_type::eof();
            return ungetc(static_cast<unsigned char>(traits_type::to_char_type(Char)), File) == EOF ? traits_type::eof() : Char;
        }

        std::streamsize
        xsgetn(
            char *Dest,
            std::streamsize Count) override
        {
            return static_cast<std::streamsize>(fread(Dest, 1, static_cast<size_t>(Count), File));
        }

        int
        sync() override
        {
            return fflush(File) == 0 ? 0 : -1;
        }

    private:
        FILE *File;
    };

    /*
     * Wide text goes to a console with WriteConsoleW and is read with ReadConsoleW; redirected
     * streams carry the ANSI code page. Either way the C stream is flushed first to keep order.
     */
    class RtcppWideStdioBuf final : public std::wstreambuf
    {
    public:
        explicit RtcppWideStdioBuf(
            FILE *Stream) : File(Stream), PendingHigh(0), Count(0)
        {
        }

    protected:
        int_type
        overflow(
            int_type Char) override
        {
            if (traits_type::eq_int_type(Char, traits_type::eof()))
                return fflush(File) == 0 ? traits_type::not_eof(Char) : traits_type::eof();

            const wchar_t Unit = traits_type::to_char_type(Char);
            return Write(&Unit, 1) ? Char : traits_type::eof();
        }

        std::streamsize
        xsputn(
            const wchar_t *Text,
            std::streamsize Size) override
        {
            return Write(Text, static_cast<size_t>(Size)) ? Size : 0;
        }

        int_type
        underflow() override
        {
            if (gptr() < egptr())
                return traits_type::to_int_type(*gptr());
            return Fill() ? traits_type::to_int_type(*gptr()) : traits_type::eof();
        }

        int_type
        pbackfail(
            int_type Char) override
        {
            /* One character of room is kept in front of each fill */
            if (eback() < gptr() && !traits_type::eq_int_type(Char, traits_type::eof()))
            {
                gbump(-1);
                *gptr() = traits_type::to_char_type(Char);
                return Char;
            }
            return traits_type::eof();
        }

        int
        sync() override
        {
            return fflush(File) == 0 ? 0 : -1;
        }

    private:
        HANDLE
        Handle() const
        {
            return reinterpret_cast<HANDLE>(_get_osfhandle(_fileno(File)));
        }

        bool
        IsConsole() const
        {
            DWORD Mode;
            return GetConsoleMode(Handle(), &Mode) != FALSE;
        }

        bool
        Write(
            const wchar_t *Text,
            size_t Size)
        {
            if (Size == 0)
                return true;

            std::wstring Units;
            if (PendingHigh)
            {
                Units.push_back(PendingHigh);
                PendingHigh = 0;
            }
            Units.append(Text, Size);

            /* A high surrogate at the end waits for its partner */
            if (Units.back() >= 0xD800 && Units.back() <= 0xDBFF)
            {
                PendingHigh = Units.back();
                Units.pop_back();
                if (Units.empty())
                    return true;
            }

            fflush(File);
            if (IsConsole())
            {
                DWORD Written = 0;
                return WriteConsoleW(Handle(), Units.data(), static_cast<DWORD>(Units.size()), &Written, nullptr) && Written == Units.size();
            }

            const int Bytes = WideCharToMultiByte(CP_ACP, 0, Units.data(), static_cast<int>(Units.size()), nullptr, 0, nullptr, nullptr);
            if (Bytes <= 0)
                return false;

            std::string Narrow(static_cast<size_t>(Bytes), '\0');
            WideCharToMultiByte(CP_ACP, 0, Units.data(), static_cast<int>(Units.size()), Narrow.data(), Bytes, nullptr, nullptr);
            return fwrite(Narrow.data(), 1, Narrow.size(), File) == Narrow.size();
        }

        bool
        Fill()
        {
            Count = 0;
            if (IsConsole())
            {
                DWORD Read = 0;
                if (!ReadConsoleW(Handle(), Buffer + 1, BufferSize - 1, &Read, nullptr) || Read == 0)
                    return false;

                /* The console hands back CR LF; streams see a plain LF */
                size_t Kept = 0;
                for (DWORD Index = 0; Index < Read; Index++)
                {
                    if (Buffer[1 + Index] == L'\r' && Index + 1 < Read && Buffer[2 + Index] == L'\n')
                        continue;
                    if (Buffer[1 + Index] == 0x1A && Kept == 0)
                        return false;
                    Buffer[1 + Kept++] = Buffer[1 + Index];
                }
                Count = Kept;
            }
            else
            {
                char Bytes[8];
                int Have = 0;
                wchar_t Units[2];
                int Produced = 0;

                for (;;)
                {
                    const int Char = getc(File);
                    if (Char == EOF)
                        return false;
                    Bytes[Have++] = static_cast<char>(Char);

                    const int Used = std::_Rt_cp_decode(GetACP(), Bytes, static_cast<size_t>(Have), Units, &Produced);
                    if (Used > 0)
                        break;
                    if (Used < 0 || Have == 8)
                    {
                        Units[0] = 0xFFFD;
                        Produced = 1;
                        break;
                    }
                }
                Buffer[1] = Units[0];
                if (Produced == 2)
                    Buffer[2] = Units[1];
                Count = static_cast<size_t>(Produced);
            }

            if (Count == 0)
                return false;
            setg(Buffer, Buffer + 1, Buffer + 1 + Count);
            return true;
        }

        static constexpr DWORD BufferSize = 256;

        FILE *File;
        wchar_t PendingHigh;
        wchar_t Buffer[BufferSize];
        size_t Count;
    };

    /* The exported function, since the _iob data import does not link in every configuration */
    FILE *
    RtcppStdFile(
        int Index)
    {
        return &__iob_func()[Index];
    }

    RtcppStdioBuf RtcppStdinBuf(RtcppStdFile(0));
    RtcppStdioBuf RtcppStdoutBuf(RtcppStdFile(1));
    RtcppStdioBuf RtcppStderrBuf(RtcppStdFile(2));
    RtcppWideStdioBuf RtcppWideStdinBuf(RtcppStdFile(0));
    RtcppWideStdioBuf RtcppWideStdoutBuf(RtcppStdFile(1));
    RtcppWideStdioBuf RtcppWideStderrBuf(RtcppStdFile(2));

    long RtcppInitCount;
}

namespace std
{
    istream cin(&RtcppStdinBuf);
    ostream cout(&RtcppStdoutBuf);
    ostream cerr(&RtcppStderrBuf);
    ostream clog(&RtcppStderrBuf);

    wistream wcin(&RtcppWideStdinBuf);
    wostream wcout(&RtcppWideStdoutBuf);
    wostream wcerr(&RtcppWideStderrBuf);
    wostream wclog(&RtcppWideStderrBuf);
}

std::ios_base::Init::Init()
{
    if (_InterlockedIncrement(&RtcppInitCount) != 1)
        return;

    cin.tie(&cout);
    cerr.tie(&cout);
    cerr.setf(ios_base::unitbuf);
    wcin.tie(&wcout);
    wcerr.tie(&wcout);
    wcerr.setf(ios_base::unitbuf);
}

std::ios_base::Init::~Init()
{
    if (_InterlockedDecrement(&RtcppInitCount) != 0)
        return;

    _RTCPP_TRY
    {
        cout.flush();
        cerr.flush();
        clog.flush();
        wcout.flush();
        wcerr.flush();
        wclog.flush();
    }
    _RTCPP_CATCH_ALL
    {
    }
}

namespace
{
    /* Constructed after the streams above, so it runs last and its destructor flushes first */
    std::ios_base::Init RtcppInitObject;
}
