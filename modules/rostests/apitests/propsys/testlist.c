/* Copyright 2026 Justin Miller <justin.miller@reactos.org> */

#define STANDALONE
#include <apitest.h>

extern void func_propdesc(void);
extern void func_proplist(void);

const struct test winetest_testlist[] =
{
    { "propdesc", func_propdesc },
    { "proplist", func_proplist },
    { 0, 0 }
};
