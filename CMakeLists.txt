cmake_minimum_required(VERSION 3.16)
project(WeiYa LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Qt 元对象编译
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTOUIC ON)
set(CMAKE_AUTORCC ON)

find_package(Qt6 REQUIRED COMPONENTS Widgets Concurrent Svg Network)

set(SOURCES
    src/common/filesystemutil.cpp
    src/common/filehash.cpp
    src/common/junkrules.cpp
    src/common/resultitem.cpp
    src/common/processadvice.cpp
    src/common/riskassessor.cpp
    src/common/feedbackstore.cpp
    src/common/fingerprintcache.cpp
    src/common/healthreport.cpp
    src/common/automainconfig.cpp
    src/common/systeminfo.cpp
    src/common/systemmetrics.cpp
    src/common/cleangroups.cpp
    src/common/dirsnapshot.cpp
    src/common/netconnections.cpp
    src/common/systemtweaks.cpp
    src/common/filelocker.cpp
    src/common/processinfo.cpp
    src/common/ruleconfig.cpp
    src/scanner/emptyfolderscanner.cpp
    src/scanner/junkfilescanner.cpp
    src/scanner/largefilescanner.cpp
    src/scanner/duplicatefilescanner.cpp
    src/scanner/similarimagescanner.cpp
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
    src/cleaner/cleanhistory.cpp
    src/treasure/antirevoke.cpp
    src/treasure/phonegenerator.cpp
    src/treasure/idcardgenerator.cpp
    src/treasure/hostsmanager.cpp
    src/treasure/netadapter.cpp
    src/treasure/netconfig.cpp
    src/treasure/netdiagnostics.cpp
    src/treasure/firewall.cpp
    src/treasure/hostscanner.cpp
    src/treasure/dnsbench.cpp
    src/treasure/autostart.cpp
    src/treasure/updatecheck.cpp
    src/ui/netmanagerwidget.cpp
    src/ui/trafficchart.cpp
    src/ui/floatingwidget.cpp
    src/ui/main.cpp
    src/ui/mainwindow.cpp
    src/ui/resultmodel.cpp
    src/ui/mutedtextdelegate.cpp
    src/ui/checkdelegate.cpp
    src/ui/riskdelegate.cpp
    src/ui/sizedelegate.cpp
    src/ui/groupheaderdelegate.cpp
    src/ui/navdelegate.cpp
    src/ui/splashscreen.cpp
    src/ui/profilepanel.cpp
    src/ui/searchpanel.cpp
    src/ui/apppanel.cpp
    src/ui/appearancepanel.cpp
    src/ui/backgroundwidget.cpp
    src/ui/animatedprogressbar.cpp
    src/ui/rainbowtitlelabel.cpp
    src/ui/theme.cpp
    src/ui/piechartwidget.cpp
    src/ui/progressring.cpp
    src/ui/historydialog.cpp
    src/ui/historytrendchart.cpp
    src/ui/metricminichart.cpp
    src/ui/dirchangedialog.cpp
    src/ui/maintenancewidget.cpp
    src/ui/connectioninspectorwidget.cpp
    src/ui/optimizationwidget.cpp
    src/ui/filelockerwidget.cpp
    src/ui/processtreepanel.cpp
    src/ui/treemapwidget.cpp
    src/ui/treasurepanel.cpp
    src/ui/antirevokewidget.cpp
    src/ui/phonegeneratorwidget.cpp
    src/ui/idcardgeneratorwidget.cpp
    src/ui/hostsmanagerwidget.cpp
    src/ui/firewallwidget.cpp
    src/ui/apptheme.cpp
    src/ui/resources/icons.qrc
)

add_executable(WeiYa ${SOURCES})

target_include_directories(WeiYa PRIVATE
    src
    src/common
    src/scanner
    src/indexer
    src/cleaner
    src/treasure
    src/ui
)

target_link_libraries(WeiYa PRIVATE Qt6::Widgets Qt6::Concurrent Qt6::Svg Qt6::Network)

# Windows 专属库：进程内存信息、快捷方式解析、COM、文件版本信息、COM GUID
if(WIN32)
    target_link_libraries(WeiYa PRIVATE psapi Shell32 Ole32 version uuid taskschd iphlpapi ws2_32 rstrtmgr)
endif()

# Windows 下把多尺寸 ico 嵌入可执行文件（桌面快捷方式/任务栏图标），并构建为 GUI 子系统
if(WIN32)
    set_target_properties(WeiYa PROPERTIES
        WIN32_EXECUTABLE TRUE
        RC_ICONS "${CMAKE_CURRENT_SOURCE_DIR}/src/ui/resources/app.ico")
endif()

# 告警严格化
if(MSVC)
    target_compile_options(WeiYa PRIVATE /W4 /utf-8)
else()
    target_compile_options(WeiYa PRIVATE -Wall -Wextra -Wpedantic)
endif()
