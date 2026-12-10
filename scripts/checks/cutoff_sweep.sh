# Check: cutoff_sweep
# How the base-case size (the cutoff at which a recursion switches to plain loops) changes the
# time of the recursive algorithms. Writes cutoff-sweep.csv (one row per run, same columns as
# timings.csv; the tile_size column holds the cutoff).
#
# For experiment 03 it runs, for every size in CUTOFF_MATRIX_SIZES, every variant in
# CUTOFF_MATRIX_VARIANTS at every cutoff in CUTOFF_MATRIX_PARAMS, and the same for polynomials
# (CUTOFF_POLY_*). The non-recursive baseline of each size (mm_loops, poly_schoolbook) is run once
# per size so the figures can show the gain against it. Skipped if no sizes are configured.
# Sourced by scripts/run.sh.

# _cutoff_sweep_group <baseline> "<variants>" "<sizes>" "<cutoffs>"
_cutoff_sweep_group() {
    local baseline="$1" variants="$2" sizes="$3" params="$4" out="$OUT_DIR/cutoff-sweep.csv"
    local size variant param result reps

    for size in $sizes; do
        case "$baseline" in  # polynomial sizes use their own repetition classes
            poly_*) reps="$(reps_for_poly "$size")" ;;
            *) reps="$(reps_for "$size")" ;;
        esac
        echo "n=$size $baseline" >&2
        result="$("$RELEASE_EXE" "$baseline" "$size" "$reps")"
        if [ ! -s "$out" ]; then
            echo "$result" | head -n 1 >"$out"
        fi
        echo "$result" | tail -n 1 >>"$out"
        for variant in $variants; do
            for param in $params; do
                echo "n=$size $variant cutoff=$param" >&2
                result="$("$RELEASE_EXE" "$variant" "$size" "$reps" "$param")"
                echo "$result" | tail -n 1 >>"$out"
            done
        done
    done
}

check_cutoff_sweep() {
    if [ -z "${CUTOFF_MATRIX_SIZES:-}${CUTOFF_POLY_SIZES:-}" ]; then
        warn "no CUTOFF_*_SIZES set in benchmark.conf; skipping cutoff_sweep"
        return 0
    fi

    ensure_release_build
    log "Cutoff sweep"
    : >"$OUT_DIR/cutoff-sweep.csv"

    if [ -n "${CUTOFF_MATRIX_SIZES:-}" ]; then
        _cutoff_sweep_group mm_loops "$CUTOFF_MATRIX_VARIANTS" "$CUTOFF_MATRIX_SIZES" "$CUTOFF_MATRIX_PARAMS"
    fi
    if [ -n "${CUTOFF_POLY_SIZES:-}" ]; then
        _cutoff_sweep_group poly_schoolbook "$CUTOFF_POLY_VARIANTS" "$CUTOFF_POLY_SIZES" "$CUTOFF_POLY_PARAMS"
    fi

    # Polynomial rows are exact: for one size all rows must have the same checksum.
    awk -F, 'NR > 1 && $2 ~ /^poly_/ {
                 if (!($1 in first)) first[$1] = $7
                 else if ($7 != first[$1]) { bad = 1; print "error: checksum differs at n=" $1 " " $2 " " $3 > "/dev/stderr" }
             }
             END { exit bad }' "$OUT_DIR/cutoff-sweep.csv" ||
        die "cutoff_sweep produced different polynomial checksums, see $OUT_DIR/cutoff-sweep.csv"
}
