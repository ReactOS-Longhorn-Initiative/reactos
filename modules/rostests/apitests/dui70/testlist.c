#define STANDALONE
#include <apitest.h>

extern void func_Layout(void);
extern void func_Value(void);

const struct test winetest_testlist[] =
{
    { "Layout", func_Layout },
    { "Value", func_Value },
    { 0, 0 }
};
