# Runs the executor headless against a replay and compares the trace report it writes with the committed one
# (cmake -P, driven by the "replay_regression" CTest entry in tests/CMakeLists.txt).
#
# Inputs (-D): EXE, WORKDIR (the executable's folder), SCRIPT (script file relative to WORKDIR), TYPE, REPLAY, EXPECTED,
#              REPORT (where the run writes its report), MAX_FRAMES. Optional: PLAYER (player script file relative to
#              WORKDIR) and PLAYER_TYPE; without them the stage runs with the default player script.
#              With -DINVINCIBLE=ON the player cannot be hit (--invincible), so the run lasts as long as the keys.
#
# The script files and their assets are copied into the game folder's script/ by the build (from data/game/script and game-assets/); when they are missing the test
# prints "SKIP:" and CTest reports it as skipped (SKIP_REGULAR_EXPRESSION).

foreach(required EXE WORKDIR SCRIPT TYPE REPLAY EXPECTED REPORT)
  if(NOT DEFINED ${required})
    message(FATAL_ERROR "RunReplayTest.cmake: -D${required}=... is required")
  endif()
endforeach()
if(NOT DEFINED MAX_FRAMES)
  set(MAX_FRAMES 0)
endif()

set(extra_arguments "")
if(INVINCIBLE)
  list(APPEND extra_arguments --invincible)
endif()

set(player_arguments "")
if(DEFINED PLAYER AND NOT PLAYER STREQUAL "")
  set(needed_player "${PLAYER}")
  set(player_arguments --player "${PLAYER}")
  if(DEFINED PLAYER_TYPE AND NOT PLAYER_TYPE STREQUAL "")
    # (an empty value would vanish from the list below and make --player-type take the next option as its value)
    list(APPEND player_arguments --player-type "${PLAYER_TYPE}")
  endif()
else()
  set(needed_player "script/player/default_player/RumiaPlayer.lua")
endif()

foreach(needed "${WORKDIR}/${SCRIPT}" "${WORKDIR}/${needed_player}")
  if(NOT EXISTS "${needed}")
    message("SKIP: ${needed} is not built or copied next to the executable")
    return()
  endif()
endforeach()

file(REMOVE "${REPORT}")
execute_process(
  COMMAND "${EXE}" --replay-test "${REPLAY}" --script "${SCRIPT}" --type "${TYPE}" ${player_arguments}
          --report "${REPORT}" --max-frames "${MAX_FRAMES}" ${extra_arguments}
  WORKING_DIRECTORY "${WORKDIR}"
  RESULT_VARIABLE exit_code
  ERROR_VARIABLE stderr_text
  OUTPUT_VARIABLE stdout_text
  TIMEOUT 600
)

if(NOT exit_code STREQUAL "0")
  message(FATAL_ERROR "The executor exited with '${exit_code}'\n${stderr_text}${stdout_text}")
endif()
if(NOT EXISTS "${REPORT}")
  message(FATAL_ERROR "The executor wrote no report to ${REPORT}\n${stderr_text}${stdout_text}")
endif()

file(READ "${REPORT}" actual)
file(READ "${EXPECTED}" expected)
string(REPLACE "\r\n" "\n" actual "${actual}")
string(REPLACE "\r\n" "\n" expected "${expected}")

if(NOT actual STREQUAL expected)
  message(FATAL_ERROR
    "The replay no longer plays back as it did.\n"
    "  expected: ${EXPECTED}\n"
    "  actual:   ${REPORT}\n"
    "Compare the two files (the first differing sample shows the frame where the stage diverged). If the change is "
    "intended, copy the actual report over the expected one.")
endif()
message("replay regression: report matches ${EXPECTED}")
