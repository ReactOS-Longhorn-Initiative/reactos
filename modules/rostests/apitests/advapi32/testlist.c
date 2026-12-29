
#define STANDALONE
#include <apitest.h>

extern void func_CreateService(void);
extern void func_DuplicateTokenEx(void);
extern void func_eventlog_supp(void);
extern void func_EventProvider(void);
extern void func_EventTrace(void);
extern void func_Hash(void);
extern void func_HKEY_CLASSES_ROOT(void);
extern void func_IsTextUnicode(void);
extern void func_LockServiceDatabase(void);
extern void func_QueryServiceConfig2(void);
extern void func_RegCreateKeyEx(void);
extern void func_RegEnumKey(void);
extern void func_RegEnumValueW(void);
extern void func_RegOpenKeyExW(void);
extern void func_RegQueryInfoKey(void);
extern void func_RegQueryValueExW(void);
extern void func_RtlEncryptMemory(void);
extern void func_SaferIdentifyLevel(void);
extern void func_ServiceArgs(void);
extern void func_ServiceEnv(void);
extern void func_ServiceNetwork(void);
extern void func_WmiAcpi(void);
extern void func_WmiDataBlock(void);
extern void func_WmiDevice(void);
extern void func_WmiGuids(void);
extern void func_WmiInstance(void);
extern void func_WmiMof(void);
extern void func_WmiMultiple(void);
extern void func_WmiNotification(void);
extern void func_WmiThermalZone(void);

const struct test winetest_testlist[] =
{
    { "CreateService", func_CreateService },
    { "DuplicateTokenEx", func_DuplicateTokenEx },
    { "eventlog_supp", func_eventlog_supp },
    { "EventProvider", func_EventProvider },
    { "EventTrace", func_EventTrace },
    { "Hash", func_Hash },
    { "HKEY_CLASSES_ROOT", func_HKEY_CLASSES_ROOT },
    { "IsTextUnicode" , func_IsTextUnicode },
    { "LockServiceDatabase" , func_LockServiceDatabase },
    { "QueryServiceConfig2", func_QueryServiceConfig2 },
    { "RegCreateKeyEx", func_RegCreateKeyEx },
    { "RegEnumKey", func_RegEnumKey },
    { "RegEnumValueW", func_RegEnumValueW },
    { "RegQueryInfoKey", func_RegQueryInfoKey },
    { "RegOpenKeyExW", func_RegOpenKeyExW },
    { "RegQueryValueExW", func_RegQueryValueExW },
    { "RtlEncryptMemory", func_RtlEncryptMemory },
    { "SaferIdentifyLevel", func_SaferIdentifyLevel },
    { "ServiceArgs", func_ServiceArgs },
    { "ServiceEnv", func_ServiceEnv },
    { "ServiceNetwork", func_ServiceNetwork },
    { "WmiAcpi", func_WmiAcpi },
    { "WmiDataBlock", func_WmiDataBlock },
    { "WmiDevice", func_WmiDevice },
    { "WmiGuids", func_WmiGuids },
    { "WmiInstance", func_WmiInstance },
    { "WmiMof", func_WmiMof },
    { "WmiMultiple", func_WmiMultiple },
    { "WmiNotification", func_WmiNotification },
    { "WmiThermalZone", func_WmiThermalZone },
    { 0, 0 }
};

