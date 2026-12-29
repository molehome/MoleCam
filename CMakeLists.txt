cmake_minimum_required(VERSION 3.24)
project(MoleCam VERSION 0.8.0 LANGUAGES CXX)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
enable_testing()

if(MSVC)
  # The processor it is for: arm64, or x64 for Intel and AMD
  string(TOLOWER "${CMAKE_VS_PLATFORM_NAME}" CPU)
  if(NOT CPU MATCHES "^(arm64|x64)$")
    message(FATAL_ERROR "Choose the processor with -A ARM64 or -A x64")
  endif()
  add_compile_options(/W4 /wd4324 /permissive- /utf-8 /guard:cf /EHsc)
  add_compile_definitions(UNICODE _UNICODE NOMINMAX WIN32_LEAN_AND_MEAN _WIN32_WINNT=0x0A00 NTDDI_VERSION=0x0A000010)
  add_link_options(/guard:cf)
endif()

# For finding mistakes with memory, never for a release: everything is slower, and stops at the first mistake. See tests/memory.ps1.
option(MOLECAM_CHECK_MEMORY "Build with the compiler's memory checker" OFF)
if(MOLECAM_CHECK_MEMORY)
  add_compile_definitions(MOLECAM_CHECK_MEMORY)
  if(MSVC)
    if(NOT CPU STREQUAL "x64")
      message(FATAL_ERROR "Microsoft's memory checker is for Intel and AMD only: use -A x64")
    endif()
    add_compile_options(/fsanitize=address /Zi)
    add_link_options(/DEBUG /INCREMENTAL:NO)
    # Every checked program needs this beside it
    get_filename_component(TOOLS ${CMAKE_CXX_COMPILER} DIRECTORY)
    add_custom_target(checker ALL COMMAND ${CMAKE_COMMAND} -E copy_if_different
      ${TOOLS}/clang_rt.asan_dynamic-x86_64.dll ${CMAKE_BINARY_DIR}/$<CONFIG>/clang_rt.asan_dynamic-x86_64.dll)
  else()
    add_compile_options(-fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer)
    add_link_options(-fsanitize=address,undefined)
  endif()
  # Makes a mistake on purpose, to show that the checker is on
  add_executable(memory_canary tests/memory_canary.cpp tests/memory_options.cpp)
  add_test(NAME checker COMMAND memory_canary)
  set_tests_properties(checker PROPERTIES ENVIRONMENT "ASAN_OPTIONS=log_path=stderr" PASS_REGULAR_EXPRESSION "heap-buffer-overflow")
endif()

add_library(common STATIC common/image.cpp)
target_include_directories(common PUBLIC common)
add_executable(image_test tests/image_test.cpp)
target_link_libraries(image_test common)
add_test(NAME image COMMAND image_test ${CMAKE_SOURCE_DIR}/pictures)

# ONNX Runtime runs the models. 1.26.0 on purpose: later official builds can send usage figures to Microsoft over the network,
# and this one has no networking in it. Check that again before changing the version (tests/no_network.py).
set(ORT_VERSION 1.26.0)
set(ORT_HASH 50cc3772668f04b8373ad65a36793f94699bc4e818f6e691fc68f1578c38ce42)
set(ORT ${CMAKE_BINARY_DIR}/onnxruntime)
if(NOT EXISTS ${ORT}/build/native/include/onnxruntime_cxx_api.h)
  file(DOWNLOAD https://api.nuget.org/v3-flatcontainer/microsoft.ml.onnxruntime/${ORT_VERSION}/microsoft.ml.onnxruntime.${ORT_VERSION}.nupkg
       ${CMAKE_BINARY_DIR}/onnxruntime.zip EXPECTED_HASH SHA256=${ORT_HASH})
  file(ARCHIVE_EXTRACT INPUT ${CMAKE_BINARY_DIR}/onnxruntime.zip DESTINATION ${ORT})
endif()

add_library(motion STATIC motion/gestures.cpp motion/motion.cpp motion/raster.cpp motion/room.cpp motion/vision.cpp)
target_include_directories(motion PUBLIC motion PRIVATE ${ORT}/build/native/include)
target_link_libraries(motion PUBLIC common)
if(MSVC)
  target_compile_options(motion PRIVATE /fp:fast /wd4244 /wd4267 /wd4305)
  set(ORT_BIN ${ORT}/runtimes/win-${CPU}/native)
  target_link_libraries(motion PUBLIC ${ORT_BIN}/onnxruntime.lib)
else()
  find_package(Threads REQUIRED)
  set(ORT_BIN ${ORT}/runtimes/linux-x64/native)
  file(CREATE_LINK libonnxruntime.so ${ORT_BIN}/libonnxruntime.so.1 SYMBOLIC)
  target_link_libraries(motion PUBLIC ${ORT_BIN}/libonnxruntime.so Threads::Threads)
endif()

add_executable(gesture_test tests/gesture_test.cpp)
target_link_libraries(gesture_test motion)
add_executable(motion_test tests/motion_test.cpp)
target_link_libraries(motion_test motion)
if(MSVC)
  target_compile_definitions(motion_test PRIVATE _CRT_SECURE_NO_WARNINGS)
endif()
add_test(NAME gestures COMMAND gesture_test)
add_test(NAME motion COMMAND motion_test ${CMAKE_SOURCE_DIR}/models ${CMAKE_SOURCE_DIR}/tests/pictures)
set_tests_properties(motion PROPERTIES TIMEOUT 2400)  # it is slow when checking memory

if(WIN32)
  set(MF mfplat mfuuid mf mfreadwrite mfsensorgroup propsys ole32 advapi32 user32 gdi32 shell32 winmm runtimeobject)

  add_library(MoleCamSource SHARED source/dllmain.cpp source/camera.cpp source/feed.cpp source/exports.def)
  target_include_directories(MoleCamSource PRIVATE source)
  target_link_libraries(MoleCamSource PRIVATE common ${MF})

  # Test only: a webcam for MoleCam to read. Its headers come first, so they replace feed.h, ids.h and modes.h.
  add_library(FakeWebcam SHARED source/dllmain.cpp source/camera.cpp source/exports.def)
  target_include_directories(FakeWebcam PRIVATE tests/fake)
  target_link_libraries(FakeWebcam PRIVATE common ${MF})
  add_executable(fake_webcam tests/fake/fake_webcam.cpp)
  target_link_libraries(fake_webcam PRIVATE ${MF})

  add_executable(make_picture tests/fake/make_picture.cpp)
  target_include_directories(make_picture PRIVATE tests)
  target_link_libraries(make_picture PRIVATE common)
  target_compile_definitions(make_picture PRIVATE _CRT_SECURE_NO_WARNINGS)

  add_library(applink STATIC app/pipe_server.cpp app/log.cpp)
  target_include_directories(applink PUBLIC app)
  target_link_libraries(applink PUBLIC common ${MF})

  add_executable(MoleCam WIN32 app/main.cpp app/engine.cpp app/webcam.cpp app/registration.cpp app/label.cpp app/picture.cpp app/updates.cpp app/app.rc app/settings.rc)
  target_include_directories(MoleCam PRIVATE update)
  set(VERSIONS MOLECAM_VERSION="${PROJECT_VERSION}" MOLECAM_VERSION_WIDE=L"${PROJECT_VERSION}")
  target_compile_definitions(MoleCam PRIVATE ${VERSIONS})
  target_link_options(MoleCam PRIVATE /MANIFEST:NO /DELAYLOAD:onnxruntime.dll
    /DELAYLOAD:comdlg32.dll /DELAYLOAD:windowscodecs.dll)  # app.rc carries the manifest
  target_link_libraries(MoleCam PRIVATE applink motion delayimp comctl32 comdlg32 windowscodecs)
  if(MOLECAM_CHECK_MEMORY)
    target_sources(MoleCam PRIVATE tests/memory_options.cpp)
  endif()

  # The only part that uses the network. The second one is for the tests, and trusts a server on this computer.
  foreach(name MoleCamUpdate MoleCamUpdateTest)
    add_executable(${name} WIN32 update/main.cpp app/app.rc)
    target_include_directories(${name} PRIVATE app)
    target_compile_definitions(${name} PRIVATE ${VERSIONS})
    target_link_options(${name} PRIVATE /MANIFEST:NO)
    if(MOLECAM_CHECK_MEMORY)
      target_sources(${name} PRIVATE tests/memory_options.cpp)
    else()  # the checker is beside the program, not in System32
      target_link_options(${name} PRIVATE /DEPENDENTLOADFLAG:0x800)
    endif()
    target_link_libraries(${name} PRIVATE winhttp bcrypt advapi32 shell32 ole32 user32)
  endforeach()
  target_compile_definitions(MoleCamUpdateTest PRIVATE MOLECAM_UPDATE_TEST)

  # For the tests. It is not installed.
  add_executable(molecam-probe tools/probe.cpp)
  target_link_libraries(molecam-probe PRIVATE common ${MF})

  add_executable(source_test tests/source_test.cpp)
  target_link_libraries(source_test PRIVATE applink)
  # The camera takes pictures only from the app, so most tests use a copy that takes them from the test program instead.
  add_library(TestSource SHARED source/dllmain.cpp source/camera.cpp source/feed.cpp source/exports.def)
  target_include_directories(TestSource PRIVATE source)
  target_compile_definitions(TestSource PRIVATE MOLECAM_SENDER=L"source_test.exe")
  target_link_libraries(TestSource PRIVATE common ${MF})
  add_test(NAME camera COMMAND source_test $<TARGET_FILE:TestSource>)
  add_test(NAME stranger COMMAND source_test $<TARGET_FILE:MoleCamSource> stranger)
  set_tests_properties(camera stranger PROPERTIES TIMEOUT 120 RUN_SERIAL TRUE)

  # What each file is, as its Properties show it. Signing will insist on this.
  function(describe target what)
    set(WHAT "${what}")
    configure_file(common/version.rc.in version_${target}.rc @ONLY)
    target_sources(${target} PRIVATE ${CMAKE_CURRENT_BINARY_DIR}/version_${target}.rc)
  endfunction()
  describe(MoleCam "MoleCam")
  describe(MoleCamUpdate "MoleCam updater")
  describe(MoleCamSource "MoleCam virtual camera")
  describe(molecam-probe "MoleCam camera check")

  # What ONNX Runtime needs beside it. The Visual C++ files are included, so nothing has to be installed first.
  add_custom_target(runtime ALL
    COMMAND ${CMAKE_COMMAND} -E copy_if_different ${ORT_BIN}/onnxruntime.dll $<TARGET_FILE_DIR:MoleCam>)
  add_dependencies(runtime MoleCam)  # which makes the folder
  set(CMAKE_INSTALL_SYSTEM_RUNTIME_LIBS_SKIP TRUE)
  set(CMAKE_INSTALL_UCRT_LIBRARIES FALSE)
  include(InstallRequiredSystemLibraries)
  # Only the ones that something here loads. tests/no_network.py fails if one is missing.
  set(CRT "msvcp140|msvcp140_1|vcruntime140")
  if(CPU STREQUAL "x64")
    string(APPEND CRT "|vcruntime140_1")
  endif()
  list(FILTER CMAKE_INSTALL_SYSTEM_RUNTIME_LIBS INCLUDE REGEX "[/\\\\](${CRT})[.]dll$")

  set(P MoleCam-${CPU})
  install(TARGETS MoleCam MoleCamUpdate RUNTIME DESTINATION ${P})
  install(TARGETS MoleCamSource RUNTIME DESTINATION ${P} ARCHIVE DESTINATION unused)
  install(FILES ${ORT_BIN}/onnxruntime.dll ${CMAKE_INSTALL_SYSTEM_RUNTIME_LIBS} DESTINATION ${P})
  install(DIRECTORY models pictures DESTINATION ${P})
  install(FILES README.md NOTICE.md DESTINATION ${P})
  install(FILES ${ORT}/LICENSE DESTINATION ${P}/licences RENAME onnxruntime.txt)
  install(FILES ${ORT}/ThirdPartyNotices.txt DESTINATION ${P}/licences RENAME onnxruntime-third-party.txt)
  install(FILES LICENSE DESTINATION ${P})
  install(FILES licences/apache-2.0.txt DESTINATION ${P}/licences)
endif()
