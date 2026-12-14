cmake_minimum_required(VERSION 3.16)
project(weiya LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Qt 元对象编译
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTOUIC ON)
set(CMAKE_AUTORCC ON)

find_package(Qt6 REQUIRED COMPONENTS Widgets Concurrent)

set(SOURCES
    src/common/filesystemutil.cpp
    src/common/filehash.cpp
    src/common/junkrules.cpp
    src/common/resultitem.cpp
    src/common/processadvice.cpp
    src/common/systeminfo.cpp
    src/common/ruleconfig.cpp
    src/scanner/emptyfolderscanner.cpp
    src/scanner/junkfilescanner.cpp
    src/scanner/largefilescanner.cpp
    src/scanner/duplicatefilescanner.cpp
    src/scanner/idlefilescanner.cpp
    src/scanner/installedappscanner.cpp
    src/scanner/processscanner.cpp
    src/scanner/startupscanner.cpp
    src/scanner/shortcutscanner.cpp
    src/scanner/chatcachescanner.cpp
    src/scanner/regorphanscanner.cpp
    src/scanner/privacytracescanner.cpp
    src/scanner/protecteddatascanner.cpp
    src/indexer/fileindex.cpp
    src/cleaner/cleaner.cpp
    src/cleaner/uninstaller.cpp
    src/ui/main.cpp
    src/ui/mainwindow.cpp
    src/ui/resultmodel.cpp
    src/ui/profilepanel.cpp
    src/ui/searchpanel.cpp
    src/ui/apppanel.cpp
    src/ui/appearancepanel.cpp
    src/ui/animatedprogressbar.cpp
    src/ui/theme.cpp
    src/ui/piechartwidget.cpp
    src/ui/apptheme.cpp
    src/ui/resources/icons.qrc
)

add_executable(weiya ${SOURCES})

target_include_directories(weiya PRIVATE
    src
    src/common
    src/scanner
    src/indexer
    src/cleaner
    src/ui
)

target_link_libraries(weiya PRIVATE Qt6::Widgets Qt6::Concurrent)

# Windows 专属库：进程内存信息、快捷方式解析、COM
if(WIN32)
    target_link_libraries(weiya PRIVATE psapi Shell32 Ole32)
endif()

# Windows 下构建为 GUI 子系统（不弹出控制台黑窗）
if(WIN32)
    set_target_properties(weiya PROPERTIES WIN32_EXECUTABLE TRUE)
endif()

# 告警严格化
if(MSVC)
    target_compile_options(weiya PRIVATE /W4 /utf-8)
else()
    target_compile_options(weiya PRIVATE -Wall -Wextra -Wpedantic)
endif()
