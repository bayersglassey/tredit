#!/bin/bash
set -euo pipefail

DEFAULT_VALGRIND_CMD="valgrind --leak-check=full --error-exitcode=1"

log() {
    echo "=== $@" >&2
}

list_tools() (
    cd tests
    find * -maxdepth 0 -type d
)

print_help() {
    echo "Usage: $0 [OPTION ...] [--] [TOOL ...]"
    echo "If no tools are passed, tests are run for all tools."
    echo "Available tools: $(list_tools)"
    echo "Options:"
    echo "       -U --update          Update expected test outputs"
    echo "                            (Instead of checking for expected outputs)"
    echo "       -m --memory-check    Check for memory leaks using valgrind"
    echo "                            (See also: --valgrind-cmd)"
    echo "          --valgrind-cmd    The command to use when running valgrind"
    echo "                            Default: $DEFAULT_VALGRIND_CMD"
    echo "       -h --help            Show this message and exit"
}


update=false
memory_check=false
valgrind_cmd="$DEFAULT_VALGRIND_CMD"
while test "$#" -ge 1
do
    opt="$1"
    shift
    case "$opt" in
        -U|--update) update=true;;
        -m|--memory-check) memory_check=true;;
        --valgrind-cmd) valgrind_cmd="$2"; shift;;
        -h|--help) print_help; exit 0;;
        --) break;;
        -*) echo -e "*** Unrecognized option: $opt\n" >&2; print_help >&2; exit 1;;
        *) set -- "$@" "$opt"; break;;
    esac
done


test "$#" -ge 1 || set -- $(list_tools)


h1="===================================="
h2="------------------------------------"
h3="####################################"


total=0
fails=0

for tool in "$@"
do
    echo >&2
    echo "$h1" >&2
    tests_dir="tests/$tool"
    tests_file="$tests_dir/tests.txt"
    test -d "$tests_dir" || {
        log "ERROR: no tests subdirectory $tests_dir"
        exit 1
    }
    test -f "$tests_file" || {
        log "ERROR: no tests file $tests_file"
        exit 1
    }
    log "Compiling tool: $tool"
    ./compile.sh "$tool"
    binfile="bin/$tool"
    test -x "$binfile" || {
        log "Compilation did not produce expected binary: $binfile"
        exit 1
    }
    log "Compilation produced binary: $binfile"
    log "Running tests under: $tests_dir"
    while IFS=: read test_name test_cmd
    do
        # Skip empty lines and lines starting with "#":
        test "${test_cmd%%#*}" != "" || continue
        # Bump the total number of tests encountered
        : $(( total++ ))
        expected_outfile="$tests_dir/expected/$test_name.out"
        actual_outfile="$tests_dir/actual/$test_name.out"
        actual_errfile="$tests_dir/actual/$test_name.err"
        if test "$memory_check" = true
        then
            cmd="$valgrind_cmd $binfile"
        else
            cmd="$binfile"
        fi
        echo "$h2" >&2
        log "Running test: $test_name"
        log "Command (cmd=$cmd): $test_cmd"
        log "Expected output stored in: $expected_outfile"
        log "Actual output (stdout) stored in: $actual_outfile"
        log "Actual stderr stored in: $actual_errfile"
        mkdir -p "$tests_dir/expected"
        mkdir -p "$tests_dir/actual"
        cmd="$cmd" /bin/bash -c "$test_cmd" >"$actual_outfile" 2>"$actual_errfile" || {
            err="$?"
            log "*** FAIL: non-zero exit code: $err"
            log "Stderr was:"
            echo "$h3" >&2
            cat "$actual_errfile" >&2
            echo "$h3" >&2
            : $(( fails++ ))
            continue
        }
        if test "$update" = true
        then
            log "Updating $expected_outfile from $actual_outfile..."
            cp "$actual_outfile" "$expected_outfile"
        elif ! test -f "$expected_outfile"
        then
            log "*** FAIL: Missing file: $expected_outfile"
            : $(( fails++ ))
        else
            log "Actual vs expected output:"
            if diff "$actual_outfile" "$expected_outfile"
            then
                log "OK!"
            else
                log "*** FAIL: actual output didn't match expected output (see diff above)"
                : $(( fails++ ))
            fi
        fi
    done <"$tests_file"
done

echo >&2
echo "$h1" >&2
log "Tests passed: $(( total - fails )) / $total"

if test "$fails" = 0
then
    log "Test suite OK!"
else
    log "*** Test suite FAIL"
    exit 1
fi
