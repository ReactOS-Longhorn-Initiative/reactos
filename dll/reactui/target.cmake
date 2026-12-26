# Copyright 2026 Justin Miller <justin.miller@reactos.org>

function(reactui_target _target)
    target_include_directories(${_target} PRIVATE ${REACTOS_SOURCE_DIR}/dll/reactui/include)
    if(ARCH STREQUAL "i386" AND NOT MSVC)
        target_compile_definitions(${_target} PRIVATE REACTUI_WIN7_ABI)
    endif()
    if(MSVC)
        target_compile_options(${_target} PRIVATE $<$<COMPILE_LANGUAGE:CXX>:/Zc:wchar_t->)
        target_compile_definitions(${_target} PRIVATE _STLP_WCHAR_T_IS_USHORT)
        target_compile_options(${_target} PRIVATE $<$<COMPILE_LANGUAGE:CXX>:/Zc:sizedDealloc->)
    endif()
endfunction()
