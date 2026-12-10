# Check: environment
# Writes environment.txt: hardware, OS, compiler, build flags, git commit and
# the experiment's benchmark parameters. Sourced by scripts/run.sh.

check_environment() {
    ensure_release_build
    log "Environment"

    local cache="$RELEASE_BUILD_DIR/CMakeCache.txt"
    local compiler
    compiler="$(grep 'CMAKE_CXX_COMPILER:' "$cache" | cut -d= -f2)"

    {
        echo "=== Environment: $EXP_NAME ==="
        echo "Date (UTC): $(date -u '+%F %T')"
        echo "Git commit: $(git -C "$REPO_ROOT" rev-parse HEAD 2>/dev/null || echo unknown)"
        if [ -n "$(git -C "$REPO_ROOT" status --porcelain -- "$EXP_REL" 2>/dev/null)" ]; then
            echo "Working tree: has uncommitted changes in $EXP_REL"
        else
            echo "Working tree: clean for $EXP_REL"
        fi
        echo
        echo "=== Operating system ==="
        grep PRETTY_NAME /etc/os-release || true
        uname -a
        echo
        echo "=== CPU ==="
        lscpu | grep -E 'Model name|^CPU\(s\)|L1d|L2|L3' || true
        echo
        echo "=== Cache geometry (per instance) ==="
        lscpu -C 2>/dev/null || echo "lscpu -C not available"
        echo "Page size: $(getconf PAGESIZE) bytes"
        echo "Transparent huge pages: $(cat /sys/kernel/mm/transparent_hugepage/enabled 2>/dev/null || echo unknown)"
        echo
        echo "=== Compiler and build ==="
        grep -E 'CMAKE_CXX_COMPILER:|CMAKE_BUILD_TYPE|CMAKE_CXX_FLAGS_RELEASE:' "$cache" || true
        "$compiler" --version | head -n 1
        cmake --version | head -n 1
        echo "No-vectorisation build adds: -fno-tree-vectorize -fno-tree-slp-vectorize"
        echo
        echo "=== Parameters (from $EXP_REL/benchmark.conf) ==="
        echo "TARGET=$TARGET"
        echo "VARIANTS=$VARIANTS"
        echo "SIZES=$SIZES"
        echo "REPS=$REPS  REPS_LARGE=$REPS_LARGE (sizes >= $LARGE_FROM)  EXTRA_ARGS=$EXTRA_ARGS"
        echo "COUNTER_SIZES=$COUNTER_SIZES  COUNTER_RUNS=$COUNTER_RUNS  NOVEC_SIZE=$NOVEC_SIZE"
        echo "COUNTER_VERSIONS=$COUNTER_VERSIONS  COUNTER_PARAMS=$COUNTER_PARAMS  COUNTER_REFERENCE=$COUNTER_REFERENCE"
        echo "TILE_SIZES=$TILE_SIZES  TILE_SWEEP_SIZES=$TILE_SWEEP_SIZES  TILE_SWEEP_NAIVE_REFERENCE_MAX=$TILE_SWEEP_NAIVE_REFERENCE_MAX"
        echo "TILE_SWEEP_VERSIONS=$TILE_SWEEP_VERSIONS"
        echo "OBLIVIOUS_PARAMS=$OBLIVIOUS_PARAMS  OBLIVIOUS_SIZES=$OBLIVIOUS_SIZES"
        if [ -n "${POLY_SIZES:-}" ]; then  # experiments with a second (polynomial) problem family
            echo "POLY_VARIANTS=${POLY_VARIANTS:-}  POLY_SIZES=$POLY_SIZES  POLY_CUTOFF=${POLY_CUTOFF:-}"
            echo "POLY_SLOW_VARIANTS=${POLY_SLOW_VARIANTS:-}  POLY_SLOW_MAX=${POLY_SLOW_MAX:-}"
            echo "REPS_HUGE=${REPS_HUGE:-} (sizes >= ${HUGE_FROM:-never})  POLY_REPS_HUGE=${POLY_REPS_HUGE:-} (sizes >= ${POLY_HUGE_FROM:-never})"
            echo "CUTOFF_MATRIX_SIZES=${CUTOFF_MATRIX_SIZES:-}  CUTOFF_MATRIX_PARAMS=${CUTOFF_MATRIX_PARAMS:-}"
            echo "CUTOFF_POLY_SIZES=${CUTOFF_POLY_SIZES:-}  CUTOFF_POLY_PARAMS=${CUTOFF_POLY_PARAMS:-}"
        fi
        if [ -n "${VERIFY_TARGET:-}" ]; then
            echo "VERIFY_TARGET=$VERIFY_TARGET  VERIFY_MATRIX_SIZES=${VERIFY_MATRIX_SIZES:-}  VERIFY_MATRIX_CUTOFF=${VERIFY_MATRIX_CUTOFF:-}"
            echo "VERIFY_STRASSEN_CUTOFF_SIZE=${VERIFY_STRASSEN_CUTOFF_SIZE:-}  VERIFY_STRASSEN_CUTOFFS=${VERIFY_STRASSEN_CUTOFFS:-}"
            echo "VERIFY_POLY_SIZES=${VERIFY_POLY_SIZES:-}  VERIFY_POLY_RANGES=${VERIFY_POLY_RANGES:-}  VERIFY_POLY_SLOW_MAX=${VERIFY_POLY_SLOW_MAX:-}"
        fi
        echo
        echo "=== Memory (matters for the largest sizes) ==="
        free -h 2>/dev/null || echo "free not available"
        echo "perf: $(perf --version 2>/dev/null || echo 'not available')"
    } >"$OUT_DIR/environment.txt"
}
