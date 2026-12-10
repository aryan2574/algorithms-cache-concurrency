# Check: verify
# Checks that the results of the algorithms are RIGHT at the large sizes of the benchmark, with
# references that are independent of the algorithms (not a timing). Needs VERIFY_TARGET (the
# verification program, experiment 03: recursive_verify). Writes two CSV files, one row per run:
#
#   poly-verification.csv  every polynomial variant in VERIFY_POLY_VARIANTS at every size in
#                          VERIFY_POLY_SIZES and every coefficient range B in VERIFY_POLY_RANGES
#                          (coefficients uniform in [-B, B]): exact comparison of all
#                          coefficients with an NTT product, schoolbook for small n, evaluation
#                          modulo 2^61 - 1, and the int64 overflow bound. The quadratic variants
#                          (VERIFY_POLY_SLOW_VARIANTS) are only run up to VERIFY_POLY_SLOW_MAX.
#   matrix-accuracy.csv    every matrix variant in VERIFY_MATRIX_VARIANTS at every size in
#                          VERIFY_MATRIX_SIZES (cutoff VERIFY_MATRIX_CUTOFF): rounding error
#                          against a long double reference and the rigorous bound, plus an exact
#                          test on integer matrices. In addition Strassen at the size
#                          VERIFY_STRASSEN_CUTOFF_SIZE with every cutoff in VERIFY_STRASSEN_CUTOFFS
#                          (how the error grows with the number of recursion levels).
#
# The program exits with a non-zero status if any check fails; this check then stops the run.
# Skipped if VERIFY_TARGET is not set. Sourced by scripts/run.sh.

# _verify_run <csv> <args...>: runs the program, appends its row to <csv> (header on first row).
_verify_run() {
    local out="$1" result status=0
    shift
    echo "verify $*" >&2
    result="$("$VERIFY_EXE" "$@")" || status=$?
    if [ ! -s "$out" ]; then
        echo "$result" | head -n 1 >"$out"
    fi
    echo "$result" | tail -n 1 >>"$out"
    if [ "$status" -ne 0 ]; then
        die "verification FAILED (exit $status): $* -- see $out"
    fi
}

# _word_in <word> <list...>: succeeds if <word> is one of the list entries.
_word_in() {
    local word="$1" item
    shift
    for item in "$@"; do
        if [ "$item" = "$word" ]; then return 0; fi
    done
    return 1
}

check_verify() {
    if [ -z "${VERIFY_TARGET:-}" ]; then
        warn "VERIFY_TARGET is not set in benchmark.conf; skipping verify"
        return 0
    fi
    ensure_verify_build
    log "Verification"

    local size variant range cutoff
    local poly_out="$OUT_DIR/poly-verification.csv" matrix_out="$OUT_DIR/matrix-accuracy.csv"
    local default_cutoff="${VERIFY_MATRIX_CUTOFF:-64}"

    if [ -n "${VERIFY_POLY_SIZES:-}" ]; then
        : >"$poly_out"
        for range in ${VERIFY_POLY_RANGES:-100}; do
            for size in $VERIFY_POLY_SIZES; do
                for variant in ${VERIFY_POLY_VARIANTS:-poly_schoolbook poly_recursive poly_karatsuba}; do
                    if [ -n "${VERIFY_POLY_SLOW_MAX:-}" ] && [ "$size" -gt "$VERIFY_POLY_SLOW_MAX" ] &&
                        _word_in "$variant" ${VERIFY_POLY_SLOW_VARIANTS:-}; then
                        continue
                    fi
                    _verify_run "$poly_out" poly "$variant" "$size" "${POLY_CUTOFF:-32}" "$range"
                done
            done
        done
    fi

    if [ -n "${VERIFY_MATRIX_SIZES:-}" ]; then
        : >"$matrix_out"
        for size in $VERIFY_MATRIX_SIZES; do
            for variant in ${VERIFY_MATRIX_VARIANTS:-mm_loops mm_recursive mm_strassen}; do
                _verify_run "$matrix_out" matrix "$variant" "$size" "$default_cutoff"
            done
        done
        if [ -n "${VERIFY_STRASSEN_CUTOFF_SIZE:-}" ]; then
            for cutoff in ${VERIFY_STRASSEN_CUTOFFS:-}; do
                # the default cutoff was already measured above if this size is in the main list
                if [ "$cutoff" = "$default_cutoff" ] && _word_in "$VERIFY_STRASSEN_CUTOFF_SIZE" $VERIFY_MATRIX_SIZES; then
                    continue
                fi
                _verify_run "$matrix_out" matrix mm_strassen "$VERIFY_STRASSEN_CUTOFF_SIZE" "$cutoff"
            done
        fi
    fi
}
