# Check: poly_timings
# Same as `timings`, but for the second problem of an experiment with two problem families
# (experiment 03: polynomial multiplication next to matrix multiplication). Runs every variant in
# POLY_VARIANTS at every size in POLY_SIZES with the cutoff POLY_CUTOFF, and writes
# poly-timings.csv (one row per run, same columns as timings.csv).
# The quadratic variants in POLY_SLOW_VARIANTS are skipped for sizes above POLY_SLOW_MAX (a run of
# schoolbook at 2^20 coefficients takes about 17 minutes); the fast algorithm continues alone.
# Skipped if POLY_VARIANTS is not set in benchmark.conf. Sourced by scripts/run.sh.

check_poly_timings() {
    if [ -z "${POLY_VARIANTS:-}" ] || [ -z "${POLY_SIZES:-}" ]; then
        warn "POLY_VARIANTS / POLY_SIZES are not set in benchmark.conf; skipping poly_timings"
        return 0
    fi

    ensure_release_build
    log "Polynomial timings"

    local out="$OUT_DIR/poly-timings.csv" size variant result slow
    : >"$out"

    for size in $POLY_SIZES; do
        for variant in $POLY_VARIANTS; do
            if [ -n "${POLY_SLOW_MAX:-}" ] && [ "$size" -gt "$POLY_SLOW_MAX" ]; then
                for slow in ${POLY_SLOW_VARIANTS:-}; do
                    if [ "$variant" = "$slow" ]; then continue 2; fi
                done
            fi
            echo "n=$size $variant" >&2
            result="$("$RELEASE_EXE" "$variant" "$size" "$(reps_for_poly "$size")" "${POLY_CUTOFF:-32}")"
            if [ ! -s "$out" ]; then
                echo "$result" | head -n 1 >"$out"
            fi
            echo "$result" | tail -n 1 >>"$out"
        done
    done

    # Columns: 1=n 2=algorithm 3=tile_size 4=repetitions 5=median_ms 6=gflops 7=checksum.
    # Polynomial arithmetic is exact (int64), so all versions must give the same checksum.
    awk -F, 'NR > 1 {
                 if (!($1 in first)) first[$1] = $7
                 else if ($7 != first[$1]) { bad = 1; print "error: checksum differs at n=" $1 " " $2 > "/dev/stderr" }
             }
             END { exit bad }' "$out" || die "poly_timings produced different checksums, see $out"
}
