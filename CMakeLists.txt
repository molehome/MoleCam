cmake_minimum_required(VERSION 3.24)
project(WinCamMotion VERSION 0.1.0 LANGUAGES CXX)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")  # nothing extra to install
enable_testing()

if(MSVC)
  add_compile_options(/W4 /wd4324 /permissive- /utf-8 /guard:cf /EHsc)
  add_compile_definitions(UNICODE _UNICODE NOMINMAX WIN32_LEAN_AND_MEAN _WIN32_WINNT=0x0A00 NTDDI_VERSION=0x0A000010)
  add_link_options(/guard:cf)
endif()

add_library(common STATIC common/image.cpp)
target_include_directories(common PUBLIC common)
add_executable(image_test tests/image_test.cpp)
target_link_libraries(image_test common)
add_test(NAME image COMMAND image_test)

if(WIN32)
  set(MF mfplat mfuuid mf mfreadwrite mfsensorgroup propsys ole32 advapi32 user32 shell32 winmm)

  add_library(WinCamMotionSource SHARED source/dllmain.cpp source/camera.cpp source/feed.cpp source/exports.def)
  target_include_directories(WinCamMotionSource PRIVATE source)
  target_link_libraries(WinCamMotionSource PRIVATE common ${MF})

  # Test only: a webcam for WinCam Motion to read. Its headers come first, so they replace feed.h, ids.h and modes.h.
  add_library(FakeWebcam SHARED source/dllmain.cpp source/camera.cpp source/exports.def)
  target_include_directories(FakeWebcam PRIVATE tests/fake)
  target_link_libraries(FakeWebcam PRIVATE common ${MF})
  add_executable(fake_webcam tests/fake/fake_webcam.cpp)
  target_link_libraries(fake_webcam PRIVATE ${MF})

  add_library(applink STATIC app/pipe_server.cpp app/log.cpp)
  target_include_directories(applink PUBLIC app)
  target_link_libraries(applink PUBLIC common ${MF})

  add_executable(WinCamMotion WIN32 app/main.cpp app/engine.cpp app/webcam.cpp app/registration.cpp app/app.rc)
  target_link_options(WinCamMotion PRIVATE /MANIFEST:NO)  # app.rc carries it
  target_link_libraries(WinCamMotion PRIVATE applink)

  add_executable(wcm-probe tools/probe.cpp)
  target_link_libraries(wcm-probe PRIVATE common ${MF})

  add_executable(source_test tests/source_test.cpp)
  target_link_libraries(source_test PRIVATE applink)
  add_test(NAME camera COMMAND source_test $<TARGET_FILE:WinCamMotionSource>)
  set_tests_properties(camera PROPERTIES TIMEOUT 120)
endif()
