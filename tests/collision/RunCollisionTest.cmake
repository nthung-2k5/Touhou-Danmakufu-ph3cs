# Runs a collision test stage through the real executor (cmake -P, driven by the collision_* CTest entries in
# tests/CMakeLists.txt). The stage and its files are copied into a folder of their own under the game's script/ folder for the
# run and removed afterwards.
#
# Inputs (-D): EXE, WORKDIR (the executable's folder), SOURCE (this folder), NAME (the test's name), STAGE (script file in
#              SOURCE), REPLAY (the keys to play), REPORT (where the run writes its report), MAX_FRAMES.
#              With EXPECTED the report must match that file. Without it the stage checks itself and has to print
#              "SHAPES <n> passed, 0 failed".
#
# Like replay_regression it prints "SKIP:" (CTest reports the test as skipped) when the game's assets are not in place.

foreach(required EXE WORKDIR SOURCE NAME STAGE REPLAY REPORT MAX_FRAMES)
  if(NOT DEFINED ${required} OR "${${required}}" STREQUAL "")
    message(FATAL_ERROR "RunCollisionTest.cmake: -D${required}=... is required")
  endif()
endforeach()

foreach(needed
    "${WORKDIR}/script/default_system/Default_ShotData.toml"
    "${WORKDIR}/script/default_system/img/Default_Shot.png"
    "${WORKDIR}/script/player/default_player/RumiaPlayer.lua"
    "${WORKDIR}/script/player/default_player/Default_Player_RumiaShotData.toml")
  if(NOT EXISTS "${needed}")
    message("SKIP: ${needed} is not built or copied next to the executable")
    return()
  endif()
endforeach()

set(folder "${WORKDIR}/script/_test_${NAME}")
file(REMOVE_RECURSE "${folder}")
file(COPY "${SOURCE}/" DESTINATION "${folder}" FILES_MATCHING PATTERN "*.lua" PATTERN "*.txt" PATTERN "*.toml" PATTERN "*.png"
     PATTERN "*.bullet" PATTERN "*.wav" PATTERN "*.obj" PATTERN "*.mtl" PATTERN "*.glb")

file(REMOVE "${REPORT}")
execute_process(
  COMMAND "${EXE}" --replay-test "${REPLAY}" --script "script/_test_${NAME}/${STAGE}" --report "${REPORT}"
          --max-frames "${MAX_FRAMES}"
  WORKING_DIRECTORY "${WORKDIR}"
  RESULT_VARIABLE exit_code
  ERROR_VARIABLE stderr_text
  OUTPUT_VARIABLE stdout_text
  TIMEOUT 600
)
file(REMOVE_RECURSE "${folder}")

set(output "${stderr_text}${stdout_text}")
if(NOT exit_code STREQUAL "0")
  message(FATAL_ERROR "The executor exited with '${exit_code}'\n${output}")
endif()
if(output MATCHES "Task threw|Luau: |signal listener failed")
  message(FATAL_ERROR "The test stage raised a script error\n${output}")
endif()
if(NOT EXISTS "${REPORT}")
  message(FATAL_ERROR "The executor wrote no report to ${REPORT}\n${output}")
endif()

if(DEFINED EXPECTED)
  if(NOT EXISTS "${EXPECTED}")
    message(FATAL_ERROR "No expected report at ${EXPECTED}; this run wrote ${REPORT}")
  endif()
  file(READ "${REPORT}" actual)
  file(READ "${EXPECTED}" expected)
  string(REPLACE "\r\n" "\n" actual "${actual}")
  string(REPLACE "\r\n" "\n" expected "${expected}")
  if(NOT actual STREQUAL expected)
    message(FATAL_ERROR
      "What touches what, or the order hits are answered in, has changed.\n"
      "  expected: ${EXPECTED}\n"
      "  actual:   ${REPORT}\n"
      "The first differing sample shows the frame where the stage diverged. If the change is intended, copy the actual "
      "report over the expected one.")
  endif()
  message("${NAME}: report matches ${EXPECTED}")
else()
  # only the stage's own lines, so a failure is easy to read
  string(REGEX MATCHALL "CHECK FAIL[^\n]*" failures "${output}")
  if(failures)
    list(JOIN failures "\n  " listed)
    message(FATAL_ERROR "${NAME}: checks failed\n  ${listed}")
  endif()
  if(NOT output MATCHES "SHAPES ([0-9]+) passed, 0 failed")
    message(FATAL_ERROR "${NAME}: the stage did not reach its summary\n${output}")
  endif()
  message("${NAME}: ${CMAKE_MATCH_1} checks passed")
endif()
