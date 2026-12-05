cmake_minimum_required(VERSION 3.20)
project(Sonividens VERSION 0.2.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

add_executable(sonividens
  src/main.cpp
  src/app.cpp
  src/audio/features.cpp
  src/audio/feature_bank.cpp
  src/audio/fft.cpp
  src/audio/live_analyzer.cpp
  src/audio/live_capture.cpp
  src/core/conductor.cpp
  src/render/visualizer.cpp
  src/render/gl.cpp
  src/render/window.cpp
  src/render/renderer.cpp
  src/render/attractors.cpp
  src/render/epicycles.cpp
  src/render/harmonograph.cpp
  src/render/pendulum_fan.cpp
  src/render/chladni.cpp
  src/render/phyllotaxis.cpp
  src/render/line_art.cpp
  src/render/math_visuals.cpp
  src/render/geometry_visuals.cpp
  src/render/live_controls.cpp
  src/render/reaction_diffusion.cpp
  src/render/field_texture.cpp
  src/render/field_visuals.cpp
  src/render/spectrum_history.cpp
  src/core/scheduler.cpp
  src/game/command.cpp
  src/game/scoring.cpp
  src/render/sonividens.manifest
  $<$<PLATFORM_ID:Windows>:src/render/sonividens.rc>
)

target_include_directories(sonividens PRIVATE src)

if (MSVC)
  target_compile_options(sonividens PRIVATE /W4 /permissive-)
  target_link_libraries(sonividens PRIVATE
    opengl32.lib user32.lib gdi32.lib
    ole32.lib mmdevapi.lib)
else()
  target_compile_options(sonividens PRIVATE -Wall -Wextra -Wpedantic)
  target_link_libraries(sonividens PRIVATE GL X11)
endif()

option(SONIVIDENS_BUILD_TESTS "Build optional offline test executables" OFF)

if (SONIVIDENS_BUILD_TESTS)
  add_executable(sonividens_fft_test
    src/tests/fft_test.cpp
    src/audio/fft.cpp
  )
  target_include_directories(sonividens_fft_test PRIVATE src)

  add_executable(sonividens_analyzer_test
    src/tests/analyzer_test.cpp
    src/audio/fft.cpp
    src/audio/live_analyzer.cpp
    src/audio/features.cpp
  )
  target_include_directories(sonividens_analyzer_test PRIVATE src)

  add_executable(sonividens_attractor_test
    src/tests/attractor_test.cpp
    src/render/attractors.cpp
  )
  target_include_directories(sonividens_attractor_test PRIVATE src)

  add_executable(sonividens_math_visuals_test
    src/tests/math_visuals_test.cpp
    src/render/epicycles.cpp
    src/render/harmonograph.cpp
    src/render/pendulum_fan.cpp
    src/render/chladni.cpp
    src/render/phyllotaxis.cpp
  )
  target_include_directories(sonividens_math_visuals_test PRIVATE src)

  add_executable(sonividens_pattern_visuals_test
    src/tests/pattern_visuals_test.cpp
    src/render/reaction_diffusion.cpp
    src/render/spectrum_history.cpp
  )
  target_include_directories(sonividens_pattern_visuals_test PRIVATE src)

  if (MSVC)
    target_compile_options(sonividens_fft_test      PRIVATE /W4 /permissive-)
    target_compile_options(sonividens_analyzer_test PRIVATE /W4 /permissive-)
    target_compile_options(sonividens_attractor_test PRIVATE /W4 /permissive-)
    target_compile_options(sonividens_math_visuals_test PRIVATE /W4 /permissive-)
    target_compile_options(sonividens_pattern_visuals_test PRIVATE /W4 /permissive-)
  else()
    target_compile_options(sonividens_fft_test      PRIVATE -Wall -Wextra -Wpedantic)
    target_compile_options(sonividens_analyzer_test PRIVATE -Wall -Wextra -Wpedantic)
    target_compile_options(sonividens_attractor_test PRIVATE -Wall -Wextra -Wpedantic)
    target_compile_options(sonividens_math_visuals_test PRIVATE -Wall -Wextra -Wpedantic)
    target_compile_options(sonividens_pattern_visuals_test PRIVATE -Wall -Wextra -Wpedantic)
  endif()
endif()

# Installation rules for packaging
install(TARGETS sonividens DESTINATION .)
install(DIRECTORY assets DESTINATION .)

# CPack configuration
set(CPACK_PACKAGE_NAME "Sonividens")
set(CPACK_PACKAGE_VENDOR "Batuhan Ozcomlekci")
set(CPACK_PACKAGE_VERSION "0.2.0")
set(CPACK_PACKAGE_DESCRIPTION_SUMMARY "Live Audio Visualizer")
set(CPACK_GENERATOR "ZIP")
include(CPack)
