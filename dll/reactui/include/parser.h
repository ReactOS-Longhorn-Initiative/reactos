/*
 * PROJECT:     ReactUI Project
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     DUIXML parser, UI Automation schema and DUIFactory declarations
 * COPYRIGHT:   Copyright 2024 Mikhail Tyukin <mishakeys20@gmail.com>
 *              Copyright 2024 Justin Miller <justin.miller@reactos.org>
 */

#pragma once

#include "types.h"

#include <list>
#include "DUIParsePlayer.h"

/* HRESULTs reported by the DUIXML parser */
#define ROSUI_E_UNKNOWN_ELEMENT_TYPE 0x800403EE
#define ROSUI_E_MISSING_ATTRIBUTE    0x800403EF
#define ROSUI_E_ENUM_NOT_FOUND       0x800403F1
#define ROSUI_E_PROPERTY_NOT_FOUND   0x800403F2

namespace DirectUI
{

enum _DUI_PARSE_STATE
{
};

typedef _DUI_PARSE_STATE DUI_PARSE_STATE;

struct LINEINFO
{
    UINT LineNumber;
    UINT LinePosition;
};

/* Stylesheet condition element kinds (<if>, <unless>, ...) */
enum ConditionType
{
    None = 0,
    If = 1,
    Unless = 2,
    IfGreater = 3,
    IfGreaterOrEqual = 4,
    IfLess = 5,
    IfLessOrEqual = 6,
};

struct XMLParserCond
{
    ConditionType Type;
    wchar_t* Text;
};

typedef bool (__stdcall* PatternSupportedCallback)(_In_ class Element* Target);

class UILIB_API Schema
{
public:
    /* Windows 8 added Drag, so Win7 binaries number the patterns after Dock one lower */
    enum Pattern
    {
        First = 0,
        Invoke = 0,
        ExpandCollapse = 1,
        GridItem = 2,
        Grid = 3,
        RangeValue = 4,
        Scroll = 5,
        ScrollItem = 6,
        SelectionItem = 7,
        Selection = 8,
        Table = 9,
        TableItem = 10,
        Toggle = 11,
        Value = 12,
        Dock = 13,
        Drag = 14,
        MultipleView = 15,
        Text = 16,
        Transform = 17,
        Window = 18,
        ItemContainer = 19,
        VirtualizedItem = 20,
        PatternCount = 21,
    };

    enum Event
    {
        FirstEvent = 0,
        ToolTipOpened = 0,
        ToolTipClosed = 1,
        StructureChanged = 2,
        MenuOpened = 3,
        AutomationPropertyChanged = 4,
        AutomationFocusChanged = 5,
        AsyncContentLoaded = 6,
        DragDragStart = 7,
        DragDragComplete = 8,
        DragDragCancel = 9,
        MenuClosed = 10,
        InvokeInvoked = 11,
        SelectionItemElementAddedToSelection = 12,
        SelectionItemElementRemovedFromSelection = 13,
        SelectionItemElementSelected = 14,
        SelectionInvalidated = 15,
        TextTextSelectionChanged = 16,
        WindowWindowOpened = 17,
        WindowWindowClosed = 18,
        LayoutInvalidated = 19,
        SystemAlert = 20,
        EventCount = 21,
    };

    struct RoleMap
    {
    };

    struct PropertyInfo
    {
    };

    struct PatternMap
    {
    };

    struct EventMap
    {
    };

    struct EventInfo
    {
    };

    struct ControlInfo
    {
    };

    struct PatternInfo
    {
    };

    Schema& operator=(_In_ const Schema& Other);
    static HRESULT WINAPI CreatePatternProvider(_In_ Pattern TargetPattern,
                                                _In_ ElementProvider* Provider,
                                                _Outptr_ IUnknown** Result);
    static Event WINAPI EventFromEventId(_In_ int EventId);
    static HRESULT WINAPI Init();
    static int WINAPI LookupAccessibleRole(_In_ int Role, _Out_opt_ bool* IsContentElement);
    static Pattern WINAPI PatternFromPatternId(_In_ int PatternId);
    static PatternSupportedCallback WINAPI PfnIsSupportedFromPattern(_In_ Pattern TargetPattern);

    static int AcceleratorKeyProperty;
    static int AccessKeyProperty;
    static int AsyncContentLoadedEvent;
    static int AutomationFocusChangedEvent;
    static int AutomationIdProperty;
    static int AutomationPropertyChangedEvent;
    static int BoundingRectangleProperty;
    static int ButtonControlType;
    static int CalendarControlType;
    static int CheckBoxControlType;
    static int ClassNameProperty;
    static int ClickablePointProperty;
    static int ComboBoxControlType;
    static int ControlTypeProperty;
    static int CultureProperty;
    static int CustomControlType;
    static int DataGridControlType;
    static int DataItemControlType;
    static int DockPattern;
    static int DocumentControlType;
    static int EditControlType;
    static int ExpandCollapsePattern;
    static int ExpandCollapse_ExpandCollapseState_Property;
    static int FrameworkId;
    static int GridItemPattern;
    static int GridItem_ColumnSpan_Property;
    static int GridItem_Column_Property;
    static int GridItem_Parent_Property;
    static int GridItem_RowSpan_Property;
    static int GridItem_Row_Property;
    static int GridPattern;
    static int Grid_ColumnCount_Property;
    static int Grid_RowCount_Property;
    static int GroupControlType;
    static int HasKeyboardFocusProperty;
    static int HeaderControlType;
    static int HeaderItemControlType;
    static int HelpTextProperty;
    static int HyperlinkControlType;
    static int ImageControlType;
    static int InvokeInvokedEvent;
    static int InvokePattern;
    static int IsContentElementProperty;
    static int IsControlElementProperty;
    static int IsEnabledProperty;
    static int IsKeyboardFocusableProperty;
    static int IsOffscreen;
    static int IsPasswordProperty;
    static int ItemContainerPattern;
    static int ItemStatusProperty;
    static int ItemTypeProperty;
    static int LabeledByProperty;
    static int LayoutInvalidatedEvent;
    static int ListControlType;
    static int ListItemControlType;
    static int LocalizedControlTypeProperty;
    static int MenuBarControlType;
    static int MenuClosedEvent;
    static int MenuControlType;
    static int MenuItemControlType;
    static int MenuOpenedEvent;
    static int MultipleViewPattern;
    static int NameProperty;
    static int NewNativeWindowHandleProperty;
    static int NullControlType;
    static int Orientation;
    static int PaneControlType;
    static int ProcessIdProperty;
    static int ProgressBarControlType;
    static int RadioButtonControlType;
    static int RangeValuePattern;
    static int RangeValue_IsReadOnly_Property;
    static int RangeValue_LargeChange_Property;
    static int RangeValue_Maximum_Property;
    static int RangeValue_Minimum_Property;
    static int RangeValue_SmallChange_Property;
    static int RangeValue_Value_Property;
    static int RuntimeIdProperty;
    static int ScrollBarControlType;
    static int ScrollItemPattern;
    static int ScrollPattern;
    static int Scroll_HorizontalScrollPercent_Property;
    static int Scroll_HorizontalViewSize_Property;
    static int Scroll_HorizontallyScrollable_Property;
    static int Scroll_VerticalScrollPercent_Property;
    static int Scroll_VerticalViewSize_Property;
    static int Scroll_VerticallyScrollable_Property;
    static int SelectionInvalidatedEvent;
    static int SelectionItemElementAddedToSelectionEvent;
    static int SelectionItemElementRemovedFromSelectionEvent;
    static int SelectionItemElementSelectedEvent;
    static int SelectionItemPattern;
    static int SelectionItem_IsSelected_Property;
    static int SelectionItem_SelectionContainer_Property;
    static int SelectionPattern;
    static int Selection_CanSelectMultiple_Property;
    static int Selection_IsSelectionRequired_Property;
    static int Selection_Selection_Property;
    static int SeparatorControlType;
    static int SliderControlType;
    static int SpinnerControlType;
    static int SplitButtonControlType;
    static int StatusBarControlType;
    static int StructureChangedEvent;
    static int TabControlType;
    static int TabItemControlType;
    static int TableControlType;
    static int TableItemPattern;
    static int TableItem_ColumnHeaderItems_Property;
    static int TableItem_RowHeaderItems_Property;
    static int TablePattern;
    static int Table_ColumnHeaders_Property;
    static int Table_RowHeaders_Property;
    static int Table_RowOrColumnMajor_Property;
    static int TextControlType;
    static int TextPattern;
    static int TextTextSelectionChangedEvent;
    static int ThumbControlType;
    static int TitleBarControlType;
    static int TogglePattern;
    static int Toggle_ToggleState_Property;
    static int ToolBarControlType;
    static int ToolTipClosedEvent;
    static int ToolTipControlType;
    static int ToolTipOpenedEvent;
    static int TransformPattern;
    static int TreeControlType;
    static int TreeItemControlType;
    static HRESULT (WINAPI* UiaHostProviderFromHwnd)(_In_ HWND Window,
                                                    _Outptr_ IRawElementProviderSimple** Provider);
    static int (WINAPI* UiaLookupId)(_In_ AutomationIdentifierType Type, _In_ const GUID* Guid);
    static HRESULT (WINAPI* UiaRaiseAutomationEvent)(_In_ IRawElementProviderSimple* Provider,
                                                    _In_ EVENTID Id);
    static HRESULT (WINAPI* UiaRaiseAutomationPropertyChangedEvent)(
        _In_ IRawElementProviderSimple* Provider, _In_ PROPERTYID Id, _In_ VARIANT OldValue,
        _In_ VARIANT NewValue);
    static HRESULT (WINAPI* UiaRaiseStructureChangedEvent)(
        _In_ IRawElementProviderSimple* Provider, _In_ StructureChangeType ChangeType,
        _In_reads_(RuntimeIdLength) int* RuntimeId, _In_ int RuntimeIdLength);
    static LRESULT (WINAPI* UiaReturnRawElementProvider)(_In_ HWND Window, _In_ WPARAM WParam,
                                                        _In_ LPARAM LParam,
                                                        _In_ IRawElementProviderSimple* Provider);
    static int ValuePattern;
    static int Value_IsReadOnly_Property;
    static int Value_Value_Property;
    static int VirtualizedItemPattern;
    static int WindowControlType;
    static int WindowPattern;
    static int WindowWindowClosedEvent;
    static int WindowWindowOpenedEvent;

private:
    static HRESULT WINAPI LookupControlInfos();
    static HRESULT WINAPI LookupEventInfos();
    static HRESULT WINAPI LookupPatternInfos();
    static HRESULT WINAPI LookupPropertyInfos();
    static HRESULT WINAPI GetProcs();

    static const RoleMap* __ptr32 const _roleMapping;
    static const ControlInfo* __ptr32 const g_controlInfoTable;
    static const EventInfo* __ptr32 const g_eventInfoTable;
    static const EventMap* __ptr32 const g_eventMapping;
    static bool g_fInited;
    static const PatternInfo* __ptr32 const g_patternInfoTable;
    static const PatternMap* __ptr32 const g_patternMapping;
    static const Schema::PropertyInfo* __ptr32 const g_propertyInfoTable;
};

typedef Value* (WINAPI* GetSheetCallback)(_In_ const wchar_t* SheetResId, _In_opt_ void* Context);
typedef void (WINAPI* ParseErrorCallback)(_In_ const wchar_t* Error, _In_opt_ const wchar_t* Detail,
                                          _In_ int Line, _In_opt_ void* Context);
typedef bool (WINAPI* UnknownAttrCallback)(_In_ const wchar_t* AttributeName,
                                           _In_opt_ void* Context);

namespace ParserTools
{

enum ExprNodeType
{
    ExprNodeType_LITERAL = 0,
    ExprNodeType_STRING = 1,
    ExprNodeType_FUNCALL = 2,
    ExprNodeType_OR = 3
};

enum TokenType
{
    TokenType_Invalid = 0,
    TokenType_Literal = 1,
    TokenType_String = 2,
    TokenType_EOI = 3
};

/* One node of a parsed attribute value expression */
struct ExprNode
{
    ExprNodeType Type;
    const wchar_t* Name;
    unsigned int ArgCount;
    ExprNode* Args;
    UINT ArgIndex;
};

class Tokenizer
{
public:
    TokenType Next();
    wchar_t PeekChar();
    bool IsWhiteSpace(_In_ wchar_t Char);
    bool IsLiteralChar(_In_ wchar_t Char);

    void SkipUntilNoWhitespace()
    {
        while (IsWhiteSpace(*m_Cursor))
            m_Cursor++;
    }

protected:
    wchar_t* m_Cursor;
    wchar_t* m_TokenStart;

    /* Character overwritten by the NUL that ends the current literal */
    wchar_t m_SavedChar;
};

class ValueParser : Tokenizer
{
public:
    ValueParser();
    ~ValueParser();
    static HRESULT Create(_Outptr_ ValueParser** Result);
    void Destroy();
    HRESULT Parse(_In_z_ const wchar_t* Text, _Outptr_ ExprNode** Root);

private:
    HRESULT Initialize();
    HRESULT ParseWorker();
    HRESULT ParseFuncall();
    HRESULT ParseOr();
    HRESULT FinishComplexNodeT(_In_ UINT FirstArg);
    HRESULT AddExprNodeT(_In_ ExprNodeType Type);
    HRESULT InsertExprNodeT(_In_ ExprNodeType Type, _In_ int Delta);
    HRESULT TransferNodes(_In_ UINT FirstPending);
    void ResetBuf();

    std::list<ExprNode*>* m_Nodes;
    std::list<ExprNode*>* m_PendingNodes;
    wchar_t* m_Buffer;
    wchar_t m_InlineBuffer[260];
};

} // namespace ParserTools

class DUIParseRecorder;

class UILIB_API DUIXmlParser
{
private:
    HMODULE m_XmlLiteModule;

public:
    DUIXmlParser(_In_ const DUIXmlParser& Other);
    DUIXmlParser();
    virtual ~DUIXmlParser();

    DUIXmlParser& operator=(_In_ const DUIXmlParser& Other);

    static HRESULT WINAPI Create(_Outptr_ DUIXmlParser** Result,
                                 _In_opt_ GetSheetCallback SheetCallback,
                                 _In_opt_ void* SheetContext,
                                 _In_opt_ ParseErrorCallback ErrorCallback,
                                 _In_opt_ void* ErrorContext);
    long CreateElement(_In_ const wchar_t* ResId, _In_opt_ class Element* Substitute,
                       _In_opt_ class Element* Parent, _Inout_opt_ unsigned long* DeferCookie,
                       _Outptr_ class Element** Result);

    void Destroy();
    void EnableDesignMode();
    GetSheetCallback GetGetSheetCallback();
    HINSTANCE GetHInstance();

    HINSTANCE GetResourceHInstance();
    long GetSheet(_In_ const wchar_t* SheetResId, _Outptr_ Value** Result);
    void* GetSheetContext();

    long LookupElement(_In_ IXmlReader* Reader, _In_ const wchar_t* ElementName,
                       _In_opt_ HINSTANCE Module, _Outptr_ struct IClassInfo** Result);
    long LookupElement(_In_ LINEINFO LineInfo, _In_ const wchar_t* ElementName,
                       _In_opt_ HINSTANCE Module, _Outptr_ struct IClassInfo** Result);

    void SetDefaultHInstance(_In_opt_ HINSTANCE Module);

    void SetGetSheetCallback(_In_opt_ GetSheetCallback Callback, _In_opt_ void* Context);
    void SetParseErrorCallback(_In_opt_ ParseErrorCallback Callback, _In_opt_ void* Context);
    void SetUnknownAttrCallback(_In_opt_ UnknownAttrCallback Callback, _In_opt_ void* Context);

    long SetPreprocessedXML(_In_z_ const wchar_t* Xml, _In_opt_ HINSTANCE Module,
                            _In_opt_ HINSTANCE ResourceModule);
    void SetUnavailableIcon(_In_opt_ HICON Icon);

    HRESULT SetXML(_In_z_ const wchar_t* Xml, _In_opt_ HINSTANCE Module,
                   _In_opt_ HINSTANCE ResourceModule);

    /* The markup must be stored as a resource of type "UIFILE" */
    HRESULT SetXMLFromResource(_In_ UINT ResourceId, _In_opt_ HINSTANCE Module,
                               _In_opt_ HINSTANCE ResourceModule);
    HRESULT SetXMLFromResource(_In_ const wchar_t* ResourceName, _In_opt_ HINSTANCE Module,
                               _In_opt_ HINSTANCE ResourceModule);
    HRESULT SetXMLFromResource(_In_ const wchar_t* ResourceName, _In_ const wchar_t* ResourceType,
                               _In_opt_ HINSTANCE Module, _In_opt_ HINSTANCE ResourceModule);
    HRESULT SetXMLFromResourceWithTheme(_In_ UINT ResourceId, _In_opt_ HINSTANCE Module,
                                        _In_opt_ HINSTANCE DefaultModule,
                                        _In_opt_ HINSTANCE ResourceModule);
    void SetRootWindowForTheming(_In_opt_ HWND RootWindow);

    long UpdateSheets(_In_ Element* Root);
    void _DestroyTables();
    long _InitializeTables();
    void SendParseError(_In_ const wchar_t* Error, _In_opt_ const wchar_t* Detail, _In_ int Line,
                        _In_ int Position, _In_ long Result);
    void SendParseError(_In_ const wchar_t* Error, _In_opt_ const wchar_t* Detail,
                        _In_opt_ IXmlReader* Reader, _In_ long Result);

    /* Exported for int, unsigned long, Value* and RECT */
    template<typename T>
    struct UILIB_API FunctionDefinition
    {
        FunctionDefinition() = delete;
        FunctionDefinition(_In_ const FunctionDefinition& Other) = delete;
        ~FunctionDefinition() = delete;

        FunctionDefinition& operator=(_In_ const FunctionDefinition& Other);
    };

    union ParsedArg
    {
    };

    long GetPropValPairInfo(_In_ IXmlReader* Reader, _In_ IClassInfo* Class,
                            _In_opt_ const wchar_t* PropertyName,
                            _In_opt_ const wchar_t* PropertyValue,
                            _Out_ const PropertyInfo** ResultProperty,
                            _Out_opt_ Value** ResultValue);
    long GetPropValPairInfo(_In_ LINEINFO Line, _In_ IClassInfo* Class,
                            _In_opt_ const wchar_t* PropertyName,
                            _In_opt_ const wchar_t* PropertyValue,
                            _Out_ const PropertyInfo** ResultProperty,
                            _Out_opt_ Value** ResultValue);

protected:
    long _EnterOnCurrentThread();
    long _SetXMLFromResource(_In_ const wchar_t* ResourceName, _In_ const wchar_t* ResourceType,
                             _In_opt_ HINSTANCE Module, _In_opt_ HINSTANCE ResourceModule,
                             _In_opt_ HINSTANCE DefaultModule);
    LINEINFO _GetLineInfo(_In_ IXmlReader* Reader);

    /* ConditionStack is a std::vector<SheetCond>*, kept opaque to avoid header coupling */
    long AddRulesToStyleSheet(_In_ IXmlReader* Reader, _In_ StyleSheet* Sheet,
                              _In_opt_ const wchar_t* ResId, _Inout_ void* ConditionStack);
    long CreateLayout(_In_ const ParserTools::ExprNode* Node,
                      _In_ long (WINAPI* LayoutCreator)(_In_ int ParamCount,
                                                        _In_reads_opt_(ParamCount) int* Params,
                                                        _Outptr_ Value** Result));
    long CreateStyleSheet(_In_ IXmlReader* Reader, _In_opt_ const wchar_t* ResId,
                          _Outptr_ StyleSheet** Result);

public:
    /* Parsed stylesheet, looked up by resid for the sheet="..." attribute */
    struct ParsedSheet
    {
        const wchar_t* ResId;
        Value* Sheet;
    };

    StyleSheet* FindStyleSheet(_In_opt_ const wchar_t* ResId);

protected:
    void ClearStyleSheets();
    long CreateXmlReader(_Outptr_ IXmlReader** Result);
    long CreateXmlReaderFromHGLOBAL(_In_opt_ void* Xml, _Outptr_ IXmlReader** Result);
    HRESULT CreateXmlReaderInputWithEncodingName(_In_ IStream* Input,
                                                 _In_z_ const wchar_t* EncodingName,
                                                 _Outptr_ IUnknown** Result);
    long GetParserCommon(_Outptr_ DUIXmlParser** Result);
    long GetValueParser(_Outptr_ ParserTools::ValueParser** Result);
    static HRESULT WINAPI GetXmlLiteDll(_Out_ HMODULE* Result);
    long Initialize();
    long InitializeParserFromXmlLiteReader(_In_ IXmlReader* Reader);
    static bool WINAPI IsThemeClassName(_In_opt_ const ParserTools::ExprNode* Node);
    long MapPropertyEnumValue(_In_opt_ const EnumMap* Map, _In_ const wchar_t* Name,
                              _Out_ int* Result);
    long MapPropertyNameToPropertyInfo(_In_ LINEINFO LineInfo, _In_ IClassInfo* Class,
                                       _In_opt_ const wchar_t* PropertyName,
                                       _Out_ const PropertyInfo** Result);
    long ParseARGBColor(_In_ const ParserTools::ExprNode* Node, _Out_ unsigned long* Result);
    long ParseArgs(_In_ const ParserTools::ExprNode* Node, _Out_writes_(ArgCount) ParsedArg* Args,
                   _In_ unsigned int ArgCount, _In_z_ const char* ArgTypes);
    long ParseAtomValue(_In_ const ParserTools::ExprNode* Node, _Outptr_ Value** Result);
    long ParseBoolValue(_In_ const ParserTools::ExprNode* Node, _Outptr_ Value** Result);
    long ParseColor(_In_ const ParserTools::ExprNode* Node, _Out_ unsigned long* Result);
    long ParseDFCFill(_In_ const ParserTools::ExprNode* Node, _Outptr_ Value** Result);
    long ParseDTBFill(_In_ const ParserTools::ExprNode* Node, _Outptr_ Value** Result);
    long ParseFillValue(_In_ const ParserTools::ExprNode* Node, _Outptr_ Value** Result);
    long ParseFunction(_In_ const wchar_t* FunctionName, _In_ const ParserTools::ExprNode* Node,
                       _Out_writes_(ArgCount) ParsedArg* Args, _In_ unsigned int ArgCount,
                       _In_z_ const char* ArgTypes);
    long ParseGTCColor(_In_ const ParserTools::ExprNode* Node, _Out_ unsigned long* Result);
    long ParseGTFStr(_In_ const ParserTools::ExprNode* Node, _Outptr_ Value** Result);
    long ParseGTMarRect(_In_ const ParserTools::ExprNode* Node, _Out_ LPRECT Result);
    long ParseGTMetInt(_In_ const ParserTools::ExprNode* Node, _Out_ int* Result);
    long ParseGradientFill(_In_ const ParserTools::ExprNode* Node, _Outptr_ Value** Result);
    long ParseGraphicGraphic(_In_ const ParserTools::ExprNode* Node, _Outptr_ Value** Result);
    long ParseGraphicHelper(_In_ bool IsScaled, _In_ const ParserTools::ExprNode* Node,
                            _Outptr_ Value** Result);
    long ParseGraphicValue(_In_ const ParserTools::ExprNode* Node, _Outptr_ Value** Result);
    long ParseIconGraphic(_In_ const ParserTools::ExprNode* Node, _Outptr_ Value** Result);
    long ParseImageGraphic(_In_ const ParserTools::ExprNode* Node, _Outptr_ Value** Result);
    long ParseIntValue(_In_ const ParserTools::ExprNode* Node, _Outptr_ Value** Result);
    long ParseLayoutValue(_In_opt_ const ParserTools::ExprNode* Node);
    long ParseLibrary(_In_ const ParserTools::ExprNode* Node, _Out_ HINSTANCE* Result);
    long ParseLiteral(_In_ const ParserTools::ExprNode* Node, _Outptr_ const wchar_t** Result);
    long ParseLiteralColor(_In_z_ const wchar_t* Text, _Out_ unsigned long* Result);
    long ParseLiteralColorInt(_In_z_ const wchar_t* Text, _Out_ int* Result);
    long ParseLiteralNumber(_In_z_ const wchar_t* Text, _Out_ int* Result);
    long ParseMagnitude(_In_z_ const wchar_t* Text, _Out_ int* Result);
    long ParseNumber(_In_ const ParserTools::ExprNode* Node, _Out_ int* Result);
    long ParsePointValue(_In_ const ParserTools::ExprNode* Node, _Outptr_ Value** Result);
    long ParseQuotedString(_In_ const ParserTools::ExprNode* Node,
                           _Outptr_ const wchar_t** Result);
    long ParseRGBColor(_In_ const ParserTools::ExprNode* Node, _Out_ unsigned long* Result);
    long ParseRect(_In_ const ParserTools::ExprNode* Node, _Out_ LPRECT Result);
    long ParseRectRect(_In_ const ParserTools::ExprNode* Node, _Out_ LPRECT Result);
    long ParseRectValue(_In_ const ParserTools::ExprNode* Node, _Outptr_ Value** Result);
    long ParseResStr(_In_ const ParserTools::ExprNode* Node, _Outptr_ Value** Result);
    long ParseResid(_In_ const ParserTools::ExprNode* Node, _Outptr_ const wchar_t** Result);
    long ParseSGraphicGraphic(_In_ const ParserTools::ExprNode* Node, _Outptr_ Value** Result);
    long ParseSGraphicHelper(_In_ bool IsScaled, _In_ const ParserTools::ExprNode* Node,
                             _Outptr_ Value** Result);
    long ParseSizeValue(_In_ const ParserTools::ExprNode* Node, _Outptr_ Value** Result);
    long ParseStringValue(_In_ const ParserTools::ExprNode* Node, _Outptr_ Value** Result);
    long ParseStyleSheets(_In_ IXmlReader* Reader);
    long ParseSysMetricInt(_In_ const ParserTools::ExprNode* Node, _Out_ int* Result);
    long ParseSysMetricStr(_In_ const ParserTools::ExprNode* Node, _Outptr_ Value** Result);
    long ParseTheme(_In_ const ParserTools::ExprNode* Node, _Outptr_ void** Result);
    static int WINAPI QuerySysMetric(_In_ int Index);
    static const wchar_t* WINAPI QuerySysMetricStr(_In_ int Index,
                                                   _Out_writes_(BufferLength) wchar_t* Buffer,
                                                   _In_ unsigned int BufferLength);
    void ReturnValueParser(_In_ ParserTools::ValueParser* Parser);
    void _LeaveOnCurrentThread();

    long _RecordElementLayout(_In_ IXmlReader* Reader, _In_z_ const wchar_t* LayoutText);
    long _RecordElementStyleSheet(_In_z_ const wchar_t* SheetResId, _In_ bool IsLocal);
    long _RecordElementTrees(_In_ IXmlReader* Reader);
    long _RecordElementWithChildren(_In_ IXmlReader* Reader, _In_ bool IsEmpty,
                                    _In_ wchar_t** ElementName);
    long _RecordInstantiateElement(_In_ IXmlReader* Reader, _In_ wchar_t** ElementName);
    long _RecordSetElementProperties(_In_ IXmlReader* Reader);
    long _RecordSetValue(_In_ IXmlReader* Reader, _In_z_ const wchar_t* AttributeName,
                         _In_z_ const wchar_t* AttributeValue);

    static const FunctionDefinition<unsigned long>* __ptr32 const s_fdClr;
    static const FunctionDefinition<Value*>* __ptr32 const s_fdFill;
    static const FunctionDefinition<Value*>* __ptr32 const s_fdGraphic;
    static const FunctionDefinition<int>* __ptr32 const s_fdInt;
    static const FunctionDefinition<RECT>* __ptr32 const s_fdRect;
    static const FunctionDefinition<Value*>* __ptr32 const s_fdString;

private:
    void SetParseState(_In_ DUI_PARSE_STATE State);

    HINSTANCE m_HInstance;
    HINSTANCE m_ResourceHInstance;
    BOOL m_IsThemed;
    IXmlReader* m_XmlReader;

    /* Value parser cached between GetValueParser and ReturnValueParser */
    ParserTools::ValueParser* m_ValueParser;
    GetSheetCallback m_GetSheetCallback;
    void* m_GetSheetContext;
    ParseErrorCallback m_ParseErrorCallback;
    void* m_ParseErrorContext;
    UnknownAttrCallback m_UnknownAttrCallback;
    void* m_UnknownAttrContext;
    std::list<DUIParsePlayer*> m_ParsePlayers;
    std::list<ParsedSheet> m_StyleSheets;
    DUIParseRecorder* m_Recorder;

    /* Thread that currently owns the parser and how often it entered */
    LONG m_OwnerThreadId;
    DWORD m_EnterCount;

    /* Window whose theme the parsed markup follows */
    HWND m_ThemeRootWindow;
};

class UILIB_API DUIFactory
{
public:
    DUIFactory(_In_opt_ HWND Window);
    ~DUIFactory();
    DUIFactory& operator=(_In_ const DUIFactory& Other);
    HRESULT CreateParser();
    DUIXmlParser* DetachParser();
    DUIXmlParser* GetParser();
    long LoadFromBuffer(_In_reads_(BufferLength) const wchar_t* Buffer, _In_ UINT_PTR BufferLength,
                        _In_ const wchar_t* ResId, _In_opt_ Element* Parent,
                        _Inout_opt_ unsigned long* DeferCookie, _Outptr_opt_ Element** Result);
    long LoadFromFile(_In_z_ const wchar_t* FileName, _In_ const wchar_t* ResId,
                      _In_opt_ Element* Parent, _Inout_opt_ unsigned long* DeferCookie,
                      _Outptr_opt_ Element** Result);
    long LoadFromResource(_In_opt_ HINSTANCE Module, _In_ const wchar_t* ResourceName,
                          _In_ const wchar_t* ResId, _In_opt_ Element* Parent,
                          _Inout_opt_ unsigned long* DeferCookie, _Outptr_opt_ Element** Result,
                          _In_opt_ const wchar_t* ResourceType);
    void __cdecl SetError(_Printf_format_string_ const wchar_t* Format, ...);

private:
    static void __stdcall s_XMLParseError(_In_ const wchar_t* Error, _In_opt_ const wchar_t* Detail,
                                          _In_ int Line, _In_ DUIFactory* Factory);
    void ClearParser();

    BOOL m_HasError;
    HINSTANCE m_HInstance;
    DUIXmlParser* m_Parser;
    HWND m_Window;
};

} // namespace DirectUI
