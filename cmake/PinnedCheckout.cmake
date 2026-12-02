# SPDX-License-Identifier: AGPL-3.0-only
# Copyright (C) 2026 Stephane P. Pericat
#
# wildband_require_pinned(dir commit what): stops configuring unless `dir` is its own git checkout, at `commit`, with no
# changed and no untracked (unignored) file. Also a script, for tests/pinned_checkout_check.sh:
#   cmake -DDIR= -DCOMMIT= -DWHAT= -P PinnedCheckout.cmake
function(wildband_require_pinned dir commit what)
    set(hint "${what} must be a git checkout of its own at ${commit}, unmodified (${dir})")
    execute_process(COMMAND git -C "${dir}" rev-parse --show-toplevel OUTPUT_VARIABLE top OUTPUT_STRIP_TRAILING_WHITESPACE ERROR_QUIET RESULT_VARIABLE failed)
    if(failed)
        message(FATAL_ERROR "${hint}: not a git checkout")
    endif()
    file(REAL_PATH "${dir}" here)
    file(REAL_PATH "${top}" top)
    if(NOT here STREQUAL top)
        message(FATAL_ERROR "${hint}: it lies inside another repository")
    endif()
    execute_process(COMMAND git -C "${dir}" rev-parse HEAD OUTPUT_VARIABLE head OUTPUT_STRIP_TRAILING_WHITESPACE ERROR_QUIET)
    if(NOT head STREQUAL commit)
        message(FATAL_ERROR "${hint}: it is at ${head}")
    endif()
    execute_process(COMMAND git -C "${dir}" --no-optional-locks status --porcelain --ignore-submodules=none OUTPUT_VARIABLE changes ERROR_QUIET)
    if(changes)
        message(FATAL_ERROR "${hint}: it has changes:\n${changes}")
    endif()
endfunction()
if(DEFINED DIR AND CMAKE_SCRIPT_MODE_FILE STREQUAL CMAKE_CURRENT_LIST_FILE)
    wildband_require_pinned("${DIR}" "${COMMIT}" "${WHAT}")
endif()
