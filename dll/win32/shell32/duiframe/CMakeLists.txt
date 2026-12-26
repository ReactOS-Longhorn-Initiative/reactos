remove_definitions(-D_WIN32_WINNT=0x502)
add_definitions(-D_WIN32_WINNT=0x602 -DUNICODE -D_UNICODE)

add_library(shellviewframe STATIC details.cpp filepreview.cpp foldertype.cpp layout.cpp panes.cpp preview.cpp tasks.cpp textpreview.cpp thumbnail.cpp thumbnailcache.cpp topview.cpp viewframe.cpp)
reactui_target(shellviewframe)
target_include_directories(shellviewframe PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(shellviewframe PRIVATE atl_classes cppstl)
add_dependencies(shellviewframe psdk)
