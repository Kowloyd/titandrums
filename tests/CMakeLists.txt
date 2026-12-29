add_executable(titan_tests
  TestMain.cpp
  Unit/ParameterTests.cpp
  DSP/SynthesisTests.cpp
  DSP/ModulationTests.cpp
  DSP/EffectTests.cpp
  Sequencer/SequencerTests.cpp
  Sequencer/GeneratorTests.cpp
  Timing/TransportTests.cpp
  MIDI/MidiTests.cpp
  Presets/PresetTests.cpp
  Integration/EngineTests.cpp
  Realtime/RealtimeTests.cpp)
target_link_libraries(titan_tests PRIVATE titan::core)
target_include_directories(titan_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR} ${CMAKE_SOURCE_DIR}/core/src)
target_compile_definitions(titan_tests PRIVATE $<$<CXX_COMPILER_ID:MSVC>:_USE_MATH_DEFINES>)
if(TITAN_SANITIZER)
  target_compile_definitions(titan_tests PRIVATE TITAN_USES_SANITIZER=1)
endif()
find_package(Threads REQUIRED)
target_link_libraries(titan_tests PRIVATE Threads::Threads)
foreach(group unit dsp sequencer timing midi presets integration realtime)
  add_test(NAME ${group} COMMAND titan_tests ${group})
endforeach()
