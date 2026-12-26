
remove_definitions(-D_WIN32_WINNT=0x502)
add_definitions(-D_WIN32_WINNT=0x602)

add_subdirectory(duser)
add_subdirectory(dui70)
add_subdirectory(test)
