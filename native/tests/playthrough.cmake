# Flight paths don't use game-state edits. Distinct opening times and tactics
# allow for legitimate trajectory differences between builds. An invalid award
# or runtime error must fail, even if a subsequent pilot would survive.
set(survived FALSE)
set(trace "")
foreach(style RANGE 0 23)
  execute_process(COMMAND ${EMULATOR} "${PLAYER}" ${style} ${EXTRA_MODE}
    OUTPUT_VARIABLE game ERROR_VARIABLE error RESULT_VARIABLE rc TIMEOUT 3)
  string(APPEND trace "\nPilot ${style} (result ${rc}):\n${game}${error}")
  if(error MATCHES "runtime error:|Sanitizer" OR NOT "${rc}" MATCHES "^[01]$")
    message(FATAL_ERROR "Invalid game state or unexpected playthrough exit. ${trace}")
  endif()
  if(rc EQUAL 0)
    message(STATUS "${game}")
    set(survived TRUE)
    break()
  endif()
endforeach()
if(NOT survived)
  message(FATAL_ERROR "No pilot met the requested live-wave regression. ${trace}")
endif()
