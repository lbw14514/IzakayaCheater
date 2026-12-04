cmake_minimum_required(VERSION 3.15)
project(IzakayaCheater VERSION 0.6.3 LANGUAGES C CXX RC)

include(CTest)

# 版本号唯一来源是上面的 project VERSION 下面的资源版本 清单版本 安装器版本都由这里生成
configure_file(config.h.in config.h @ONLY)
configure_file(app.manifest.in ${PROJECT_BINARY_DIR}/app.manifest @ONLY)
configure_file(resource.rc.in ${PROJECT_BINARY_DIR}/resource.rc @ONLY)
# installer/installer.iss 通过 #include "..\build\version.iss" 取版本
configure_file(installer/version.iss.in ${PROJECT_BINARY_DIR}/version.iss @ONLY)

find_package(wxWidgets 3.2 REQUIRED COMPONENTS core base)
include(${wxWidgets_USE_FILE})

add_library(minhook STATIC
    third_party/minhook/src/buffer.c
    third_party/minhook/src/hook.c
    third_party/minhook/src/trampoline.c
    third_party/minhook/src/hde/hde64.c)

target_include_directories(minhook SYSTEM PUBLIC
    ${PROJECT_SOURCE_DIR}/third_party/minhook/include)
target_include_directories(minhook PRIVATE
    ${PROJECT_SOURCE_DIR}/third_party/minhook/src
    ${PROJECT_SOURCE_DIR}/third_party/minhook/src/hde)

set_target_properties(minhook PROPERTIES
    C_STANDARD 99
    C_STANDARD_REQUIRED ON)

if(MSVC)
    target_compile_options(minhook PRIVATE /W0)
else()
    target_compile_options(minhook PRIVATE -w)
endif()

add_library(IzakayaCheatCore SHARED
    core/dllmain.cpp
    core/features.cpp
    core/game_api.cpp
    core/il2cpp_api.cpp
    core/ipc_server.cpp
    core/log.cpp
    core/main_thread.cpp
    core/special_actions.cpp)

target_include_directories(IzakayaCheatCore PRIVATE
    ${PROJECT_SOURCE_DIR}
    ${PROJECT_SOURCE_DIR}/core)

target_link_libraries(IzakayaCheatCore PRIVATE minhook)

set_target_properties(IzakayaCheatCore PROPERTIES
    CXX_STANDARD 11
    CXX_STANDARD_REQUIRED ON
    CXX_EXTENSIONS OFF
    PREFIX ""
    OUTPUT_NAME "IzakayaCheatCore")

if(MINGW)
    target_link_options(IzakayaCheatCore PRIVATE -static -static-libgcc -static-libstdc++)
elseif(MSVC)
    target_compile_options(IzakayaCheatCore PRIVATE /W4 /WX /utf-8)
endif()

if(NOT MSVC)
    target_compile_options(IzakayaCheatCore PRIVATE -Wall -Wextra -Werror)
endif()

add_executable(IzakayaCheater
    ${PROJECT_BINARY_DIR}/resource.rc
    autostart.cpp
    backup_manager.cpp
    json_lite.cpp
    main.cpp
    save_editor.cpp
    trainer_client.cpp
    trainer_injector.cpp
    util.cpp
    web_server.cpp
    webview_host.cpp)

add_dependencies(IzakayaCheater IzakayaCheatCore)

target_include_directories(IzakayaCheater PRIVATE
    ${PROJECT_BINARY_DIR}
    ${PROJECT_SOURCE_DIR})
# 第三方头文件按系统头文件处理 它自己的警告不计入警告即错误
target_include_directories(IzakayaCheater SYSTEM PRIVATE
    ${PROJECT_SOURCE_DIR}/third_party/webview2/include)

target_link_libraries(IzakayaCheater PRIVATE ${wxWidgets_LIBRARIES} ws2_32 bcrypt advapi32)

add_custom_command(TARGET IzakayaCheater POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
            ${CMAKE_CURRENT_SOURCE_DIR}/third_party/webview2/x64/WebView2Loader.dll
            $<TARGET_FILE_DIR:IzakayaCheater>/WebView2Loader.dll
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
            $<TARGET_FILE:IzakayaCheatCore>
            $<TARGET_FILE_DIR:IzakayaCheater>/IzakayaCheatCore.dll)

add_custom_target(sync_web ALL
    COMMAND ${CMAKE_COMMAND} -E copy_directory
            ${CMAKE_CURRENT_SOURCE_DIR}/web
            $<TARGET_FILE_DIR:IzakayaCheater>/web)
add_dependencies(sync_web IzakayaCheater)

if(MINGW)
    get_filename_component(MINGW_RUNTIME_DIR "${CMAKE_CXX_COMPILER}" DIRECTORY)
    foreach(runtime_dll libwinpthread-1.dll libstdc++-6.dll libgcc_s_seh-1.dll)
        if(EXISTS "${MINGW_RUNTIME_DIR}/${runtime_dll}")
            add_custom_command(TARGET IzakayaCheater POST_BUILD
                COMMAND ${CMAKE_COMMAND} -E copy_if_different
                        "${MINGW_RUNTIME_DIR}/${runtime_dll}"
                        "$<TARGET_FILE_DIR:IzakayaCheater>/${runtime_dll}")
        endif()
    endforeach()
endif()

set_target_properties(IzakayaCheater PROPERTIES
    CXX_STANDARD 11
    CXX_STANDARD_REQUIRED ON
    CXX_EXTENSIONS OFF)

if(MINGW)
    target_link_options(IzakayaCheater PRIVATE -mwindows -static-libgcc -static-libstdc++)
elseif(MSVC)
    set_target_properties(IzakayaCheater PROPERTIES WIN32_EXECUTABLE ON)
    target_link_options(IzakayaCheater PRIVATE /MANIFEST:NO)
endif()

if(MSVC)
    target_compile_options(IzakayaCheater PRIVATE /W4 /WX /utf-8)
else()
    target_compile_options(IzakayaCheater PRIVATE -Wall -Wextra -Werror)
endif()

if(BUILD_TESTING)
    # 被测的生产代码保持 C++11 与主程序一致
    add_library(save_editor_testlib STATIC
        backup_manager.cpp
        json_lite.cpp
        save_editor.cpp
        util.cpp)
    target_include_directories(save_editor_testlib PRIVATE
        ${PROJECT_SOURCE_DIR})
    target_link_libraries(save_editor_testlib PUBLIC bcrypt advapi32 shell32)
    set_target_properties(save_editor_testlib PROPERTIES
        CXX_STANDARD 11
        CXX_STANDARD_REQUIRED ON
        CXX_EXTENSIONS OFF)

    # 测试文件因为 <filesystem> 要 C++17 CMake 对 GCC 不认单个源文件的 CXX_STANDARD 所以拆成两个目标
    add_executable(save_editor_byte_test
        tests/save_editor_byte_test.cpp)
    target_include_directories(save_editor_byte_test PRIVATE
        ${PROJECT_SOURCE_DIR})
    target_link_libraries(save_editor_byte_test PRIVATE save_editor_testlib)
    set_target_properties(save_editor_byte_test PROPERTIES
        CXX_STANDARD 17
        CXX_STANDARD_REQUIRED ON
        CXX_EXTENSIONS OFF)
    # 自有目标一律警告即错误 测试相关的两个也不例外
    foreach(iz_target save_editor_testlib save_editor_byte_test)
        if(MSVC)
            target_compile_options(${iz_target} PRIVATE /W4 /WX /utf-8)
        else()
            target_compile_options(${iz_target} PRIVATE -Wall -Wextra -Werror)
        endif()
    endforeach()
    add_test(NAME save_editor_byte
        COMMAND save_editor_byte_test "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/source.memory")
endif()
