
remove_definitions(-D_WIN32_WINNT=0x502)
add_definitions(-D_WIN32_WINNT=0x602)

set(REACTUI_INCLUDE_DIR ${CMAKE_CURRENT_SOURCE_DIR}/include)

function(reactui_target _target)
    target_include_directories(${_target} PRIVATE ${REACTUI_INCLUDE_DIR})
    if(MSVC)
        target_compile_options(${_target} PRIVATE $<$<COMPILE_LANGUAGE:CXX>:/Zc:wchar_t->)
        target_compile_definitions(${_target} PRIVATE _STLP_WCHAR_T_IS_USHORT)
        target_compile_options(${_target} PRIVATE $<$<COMPILE_LANGUAGE:CXX>:/Zc:sizedDealloc->)
    endif()
endfunction()

add_subdirectory(duser)
add_subdirectory(dui70)
add_subdirectory(test)
