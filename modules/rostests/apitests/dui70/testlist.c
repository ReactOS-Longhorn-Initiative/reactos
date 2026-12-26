#define STANDALONE
#include <apitest.h>

#ifdef REACTUI_WIN7_ABI
extern void func_Exports(void);
#endif
extern void func_Layout(void);
extern void func_Value(void);

const struct test winetest_testlist[] =
{
#ifdef REACTUI_WIN7_ABI
    { "Exports", func_Exports },
#endif
    { "Layout", func_Layout },
    { "Value", func_Value },
    { 0, 0 }
};
