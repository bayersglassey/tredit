#!/bin/bash
set -euo pipefail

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
    echo "       -U --update      Update expected test outputs"
    echo "       -h --help        Show this message and exit"
}


update=false
while test "$#" -ge 1
do
    opt="$1"
    shift
    case "$opt" in
        -U|--update) update=true;;
        -h|--help) print_help; exit 0;;
        --) break;;
        -*) echo -e "*** Unrecognized option: $opt\n" >&2; print_help >&2; exit 1;;
        *) set -- "$@" "$opt"; break;;
    esac
done


test "$#" -ge 1 || set -- $(list_tools)


total=0
fails=0

for tool in "$@"
do
    echo >&2
    echo "====================================" >&2
    tests_dir="tests/$tool"
    tests_file="$tests_dir/tests.txt"
    test -d "$tests_dir" || {
        log "Skipping $tool: no tests subdirectory $tests_dir"
        continue
    }
    test -f "$tests_file" || {
        log "Skipping $tool: no tests file $tests_file"
        continue
    }
    log "Compiling tool: $tool"
    ./compile.sh "$tool"
    log "Running tests under: $tests_dir"
    while IFS=: read test_name test_cmd
    do
        : $(( total++ ))
        expected_outfile="$tests_dir/expected/$test_name.out"
        actual_outfile="$tests_dir/actual/$test_name.out"
        actual_errfile="$tests_dir/actual/$test_name.err"
        echo "---------------------------------" >&2
        log "Running test: $test_name"
        log "Command: $test_cmd"
        log "Expected output stored in: $expected_outfile"
        log "Actual output (stdout) stored in: $actual_outfile"
        log "Actual stderr stored in: $actual_errfile"
        mkdir -p "$tests_dir/expected"
        mkdir -p "$tests_dir/actual"
        /bin/bash -c "$test_cmd" >"$actual_outfile" 2>"$actual_errfile"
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
echo "====================================" >&2
log "Tests passed: $(( total - fails )) / $total"

if test "$fails" = 0
then
    log "Test suite OK!"
else
    log "*** Test suite FAIL"
    exit 1
fi
