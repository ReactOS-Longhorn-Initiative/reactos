#define STANDALONE
#include <apitest.h>

extern void func_Value(void);

const struct test winetest_testlist[] =
{
    { "Value", func_Value },
    { 0, 0 }
};
