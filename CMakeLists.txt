cmake_minimum_required(VERSION 3.19)
project(Route_Planner LANGUAGES CXX)

find_package(Qt6 6.5 REQUIRED COMPONENTS Core Widgets)

qt_standard_project_setup()
set(CMAKE_AUTORCC ON)

qt_add_executable(Route_Planner
    WIN32 MACOSX_BUNDLE
    main.cpp
    mainwindow.cpp
    mainwindow.h
    mainwindow.ui
    graph.h graph.cpp
    dijkstra.h dijkstra.cpp
    egyptloader.h egyptloader.cpp
)

# دمج ملف البيانات جوه البرنامج صراحةً
qt_add_resources(Route_Planner "egypt_data"
    PREFIX "/"
    FILES egypt_places.csv
)

# نسخة احتياطية: ننسخ الملف جنب الـ exe
add_custom_command(TARGET Route_Planner POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        ${CMAKE_CURRENT_SOURCE_DIR}/egypt_places.csv
        $<TARGET_FILE_DIR:Route_Planner>
)

target_link_libraries(Route_Planner
    PRIVATE
        Qt::Core
        Qt::Widgets
)

include(GNUInstallDirs)
install(TARGETS Route_Planner
    BUNDLE  DESTINATION .
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
    LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
)

qt_generate_deploy_app_script(
    TARGET Route_Planner
    OUTPUT_SCRIPT deploy_script
    NO_UNSUPPORTED_PLATFORM_ERROR
)
install(SCRIPT ${deploy_script})