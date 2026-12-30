# Runs every sample stage (data/game/script/sample, copied to the game's script/sample/) through the real executor for a while
# (cmake -P, driven by the sample_smoke CTest entry in tests/CMakeLists.txt). A sample passes when the executor writes its
# report and no script error was logged; a file without a "--@kind" header is a library and is skipped.
#
# Inputs (-D): EXE, WORKDIR (the executable's folder), REPLAY (the keys to play), REPORT_DIR (where the reports go), MAX_FRAMES.
#
# Like the other stage tests it prints "SKIP:" (CTest reports the test as skipped) when the game's assets are not in place.

foreach(required EXE WORKDIR REPLAY REPORT_DIR MAX_FRAMES)
  if(NOT DEFINED ${required} OR "${${required}}" STREQUAL "")
    message(FATAL_ERROR "RunSampleSmoke.cmake: -D${required}=... is required")
  endif()
endforeach()

foreach(needed
    "${WORKDIR}/script/default_system/Default_ShotData.toml"
    "${WORKDIR}/script/player/default_player/RumiaPlayer.lua"
    "${WORKDIR}/script/sample")
  if(NOT EXISTS "${needed}")
    message("SKIP: ${needed} is not built or copied next to the executable")
    return()
  endif()
endforeach()

file(MAKE_DIRECTORY "${REPORT_DIR}")
file(GLOB samples RELATIVE "${WORKDIR}/script/sample" "${WORKDIR}/script/sample/*.lua")
list(SORT samples)

set(failed "")
set(ran 0)
foreach(sample IN LISTS samples)
  file(STRINGS "${WORKDIR}/script/sample/${sample}" header LIMIT_COUNT 20 REGEX "^--@kind ")
  if(NOT header)
    continue() # a library, not a stage
  endif()

  string(REGEX REPLACE "\.lua$" ".report.json" report "${REPORT_DIR}/${sample}")
  file(REMOVE "${report}")
  execute_process(
    COMMAND "${EXE}" --replay-test "${REPLAY}" --script "script/sample/${sample}" --type ""
            --player script/player/default_player/RumiaPlayer.lua --report "${report}" --max-frames "${MAX_FRAMES}" --invincible
    WORKING_DIRECTORY "${WORKDIR}"
    RESULT_VARIABLE exit_code
    ERROR_VARIABLE stderr_text
    OUTPUT_VARIABLE stdout_text
    TIMEOUT 300
  )
  math(EXPR ran "${ran} + 1")
  set(output "${stderr_text}${stdout_text}")

  set(problem "")
  if(NOT exit_code STREQUAL "0")
    set(problem "the executor exited with '${exit_code}'")
  elseif(output MATCHES "(Task threw|Luau: |signal listener failed)[^\n]*")
    set(problem "script error: ${CMAKE_MATCH_0}")
  elseif(NOT EXISTS "${report}")
    set(problem "no report written")
  endif()

  if(problem)
    list(APPEND failed "${sample}: ${problem}")
  else()
    file(READ "${report}" text)
    string(REGEX MATCH "\"result\": \"([A-Za-z]+)\", *\"frames\": ([0-9]+)" _ "${text}")
    message("${sample}: ${CMAKE_MATCH_1} after ${CMAKE_MATCH_2} frames")
  endif()
endforeach()

if(failed)
  list(JOIN failed "\n  " listed)
  message(FATAL_ERROR "Samples that failed:\n  ${listed}")
endif()
message("sample_smoke: ${ran} samples ran without a script error")
