add_library(metalidim_engine STATIC
  src/Types.cpp
  src/Params.cpp
  src/Genre.cpp
  src/Meter.cpp
  src/Groove.cpp
  src/DoubleBass.cpp
  src/Blast.cpp
  src/Fill.cpp
  src/Performance.cpp
  src/Humanizer.cpp
  src/Generator.cpp
  src/Variation.cpp
  src/Json.cpp
  src/DrumMap.cpp
  src/LibraryMaps.generated.cpp
  src/Midi.cpp
  src/Project.cpp
  src/Analysis.cpp
  src/Editing.cpp
  src/SampleKit.cpp
  src/DrumMapImport.cpp
)
target_include_directories(metalidim_engine PUBLIC include PRIVATE src)
target_compile_features(metalidim_engine PUBLIC cxx_std_17)
set_target_properties(metalidim_engine PROPERTIES POSITION_INDEPENDENT_CODE ON)
if(MSVC)
  target_compile_options(metalidim_engine PRIVATE /W4 /permissive- /utf-8)
else()
  target_compile_options(metalidim_engine PRIVATE -Wall -Wextra -Wpedantic -Wshadow -Wconversion -Wno-sign-conversion)
endif()
