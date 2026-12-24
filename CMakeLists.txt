cmake_minimum_required(VERSION 3.18)
project(b1format VERSION 1.0.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Release)
endif()

add_library(b1format STATIC
  src/format.cpp src/zeichen.cpp src/excel.cpp src/schnittstelle.cpp
  third_party/pugixml/pugixml.cpp
  third_party/miniz/miniz.c third_party/miniz/miniz_tdef.c
  third_party/miniz/miniz_tinfl.c third_party/miniz/miniz_zip.c)
target_include_directories(b1format PUBLIC include PRIVATE src
  third_party/miniz third_party/pugixml)
# Dateien über 2 GB werden nicht gebraucht; Archive liegen vollständig im Speicher.
target_compile_definitions(b1format PRIVATE MINIZ_NO_STDIO MINIZ_NO_TIME)

if(MSVC)
  target_compile_options(b1format PUBLIC /utf-8)
else()
  set_source_files_properties(src/format.cpp src/zeichen.cpp src/excel.cpp src/schnittstelle.cpp
    PROPERTIES COMPILE_OPTIONS "-Wall;-Wextra")
endif()

# Brücke für die App. Auf dem PC nur zum Testen (-DB1_JNI=ON, benötigt ein JDK).
option(B1_JNI "JNI-Bibliothek bauen" ${ANDROID})
if(B1_JNI)
  add_library(b1format_jni SHARED android/jni/b1format_jni.cpp)
  target_include_directories(b1format_jni PRIVATE src)
  target_link_libraries(b1format_jni PRIVATE b1format)
  if(ANDROID)
    target_link_options(b1format_jni PRIVATE "-Wl,-z,max-page-size=16384")
  else()
    find_package(JNI REQUIRED)
    target_include_directories(b1format_jni PRIVATE ${JNI_INCLUDE_DIRS})
  endif()
endif()

if(NOT ANDROID)
  add_executable(b1konverter tools/b1konverter.cpp)
  target_link_libraries(b1konverter PRIVATE b1format)
  if(MINGW)
    target_link_options(b1konverter PRIVATE -municode)
  endif()

  enable_testing()
  add_executable(b1tests tests/tests.cpp)
  target_link_libraries(b1tests PRIVATE b1format)
  add_test(NAME b1tests COMMAND b1tests ${CMAKE_CURRENT_SOURCE_DIR}/tests/daten)
endif()
