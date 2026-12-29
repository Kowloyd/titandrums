# The independent DSP core. No dependency except the C++20 standard library.
add_library(titan_core STATIC
  src/Engine.cpp
  src/Parameters/Parameters.cpp
  src/Presets/Factory.cpp
  src/Presets/Preset.cpp
  src/Presets/PresetLibrary.cpp
  src/Sequencer/Generators.cpp
  src/Sequencer/Sequencer.cpp
  src/Modulation/Modulation.cpp
  src/Voice/Voice.cpp
  src/Voice/VoiceManager.cpp
  src/Synthesis/BodyEngine.cpp
  src/Synthesis/ImpactEngine.cpp
  src/Synthesis/MembraneModes.cpp
  src/Synthesis/NoiseEngine.cpp
  src/Synthesis/SubEngine.cpp
  src/Effects/FxRack.cpp
  src/Effects/Reverb.cpp
  src/Utilities/Json.cpp)
add_library(titan::core ALIAS titan_core)

target_include_directories(titan_core PUBLIC include PRIVATE src)
target_compile_features(titan_core PUBLIC cxx_std_20)

if(MSVC)
  target_compile_options(titan_core PRIVATE /W4 /utf-8 /wd4324)
else()
  target_compile_options(titan_core PRIVATE -Wall -Wextra -Wshadow -Wconversion -Wno-sign-conversion
    $<$<CXX_COMPILER_ID:GNU>:-Wno-psabi>)
  if(TITAN_NATIVE_ARCH)
    target_compile_options(titan_core PRIVATE -march=native)
  endif()
endif()
