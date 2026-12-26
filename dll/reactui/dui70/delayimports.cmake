# Copyright 2026 Justin Miller <justin.miller@reactos.org>

# Match the linker's import library by excluding private compatibility aliases.
file(STRINGS dui70_exports.def exports)
list(FILTER exports EXCLUDE REGEX "[ \t]PRIVATE([ \t]|$)")
string(REPLACE ";" "\n" exports "${exports}\n")

# RosBE dlltool strips stdcall suffixes from delay imports unless given an explicit import name.
string(REGEX REPLACE "([^ \t\r\n]+@[0-9]+)( +@[0-9]+)" "\\1\\2 == \\1" exports "${exports}")
file(WRITE dui70_delay.def "${exports}")
