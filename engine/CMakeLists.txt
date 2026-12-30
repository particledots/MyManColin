# The My Man Colin audio engine. Plain C++17, no JUCE, no plugin code.

add_library(colin_engine STATIC
    src/Engine.cpp
    src/Reverb.cpp
    src/Resampler.cpp
    src/Tables.cpp
)
target_include_directories(colin_engine PUBLIC include)
target_compile_features(colin_engine PUBLIC cxx_std_17)
# No fused multiply-add: Apple Silicon has it and Intel (as we build for it) does not, and the voice is chaotic, so the
# two would drift apart. See Maths.h.
if(NOT MSVC)
    target_compile_options(colin_engine PRIVATE -ffp-contract=off -Wall -Wextra)
endif()

if(COLIN_BUILD_TESTS)
    add_executable(colin_engine_test tests/engine_test.cpp)
    target_link_libraries(colin_engine_test PRIVATE colin_engine)
    add_test(NAME engine COMMAND colin_engine_test)
endif()
