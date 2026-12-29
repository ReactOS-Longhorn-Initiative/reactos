#define STANDALONE
#include <apitest.h>

extern void func_RootWmi(void);

const struct test winetest_testlist[] =
{
    { "RootWmi", func_RootWmi },
    { 0, 0 }
};
