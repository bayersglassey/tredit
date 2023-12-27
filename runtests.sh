#!/bin/bash
set -euo pipefail

DEFAULT_VALGRIND_CMD="valgrind --leak-check=full --show-leak-kinds=all --error-exitcode=2"

log() {
    echo "=== $@" >&2
}

errlog() {
    echo "*** $@" >&2
}

list_tools() (
    cd tests
    find * -maxdepth 0 -type d
)

print_help() {
    echo "Usage: $0 [OPTION ...] [--] [TOOL ...]"
    echo "If no tools are passed, tests are run for all tools."
    echo "Available tools:"
    list_tools | sed 's/^/* /'
    echo "Options:"
    echo "       -t --tool            Only run tests for the given tool"
    echo "                            (Can be passed multiple times)"
    echo "       -n --test-name       Only run the given test"
    echo "                            (Can be passed multiple times)"
    echo "       -l --list-tests      Only list tests for the given tool(s)"
    echo "                            (So, don't compile any tools or run any tests)"
    echo "       -U --update          Update expected test outputs"
    echo "                            (Instead of checking for expected outputs)"
    echo "       -m --memory-check    Check for memory leaks using valgrind"
    echo "                            (See also: --valgrind-cmd)"
    echo "          --valgrind-cmd    The command to use when running valgrind"
    echo "                            Default: $DEFAULT_VALGRIND_CMD"
    echo "       -v --verbose         Output the stdout/stderr of every test"
    echo "       -h --help            Show this message and exit"
}


tools=
tests=
list_tests=false
update=false
memory_check=false
valgrind_cmd="$DEFAULT_VALGRIND_CMD"
verbose=false
while test "$#" -ge 1
do
    opt="$1"
    shift
    case "$opt" in
        -t|--tool) tools="$tools $1"; shift;;
        -n|--test-name) tests="$tests $1"; shift;;
        -l|--list-tests) list_tests=true;;
        -U|--update) update=true;;
        -m|--memory-check) memory_check=true;;
        --valgrind-cmd) valgrind_cmd="$1"; shift;;
        -v|--verbose) verbose=true;;
        -h|--help) print_help; exit 0;;
        --) break;;
        -*) errlog "Unrecognized option: $opt"; print_help >&2; exit 1;;
        *) set -- "$@" "$opt"; break;;
    esac
done


test "$#" = 0 || {
    errlog "Positional arguments not allowed"
    exit 1
}


test -n "$tools" || tools="$(list_tools)"


h1="===================================="
h2="------------------------------------"
h3="####################################"


total=0
fails=0

for tool in $tools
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
    if test "$list_tests" = true
    then
        log "Listing tests under: $tests_dir"
    else
        log "Compiling tool: $tool"
        ./compile.sh "$tool"
        binfile="bin/$tool"
        test -x "$binfile" || {
            log "Compilation did not produce expected binary: $binfile"
            exit 1
        }
        log "Compilation produced binary: $binfile"
        log "Running tests under: $tests_dir"
    fi
    while read expected_err test_name test_cmd
    do
        # Skip empty lines and lines starting with "#":
        test "${test_cmd%%#*}" != "" || continue
        if test "$list_tests" = true
        then
            echo "* $test_name" >&2
            continue
        fi
        # Skip tests other than the ones specified by user (if any)
        test -z "$tests" || echo " $tests " | grep -q " $test_name " || {
            echo "$h2" >&2
            log "Skipping test: $test_name"
            continue
        }
        # Bump the total number of tests encountered
        : $(( total++ ))
        expected_outfile="$tests_dir/expected/$test_name.out"
        expected_errfile="$tests_dir/expected/$test_name.err"
        actual_outfile="$tests_dir/actual/$test_name.out"
        actual_errfile="$tests_dir/actual/$test_name.err"
        actual_valgrindfile="$tests_dir/actual/$test_name.valgrind.log"
        if test "$memory_check" = true
        then
            cmd="$valgrind_cmd --log-file=$actual_valgrindfile $binfile"
        else
            cmd="$binfile"
        fi
        echo "$h2" >&2
        log "Running test $total: $test_name"
        log "Command (cmd=$cmd): $test_cmd"
        log "Expected output stored in: $expected_outfile"
        log "Expected stderr stored in: $expected_errfile"
        log "Expected exit code: $expected_err"
        log "Actual output (stdout) stored in: $actual_outfile"
        log "Actual stderr stored in: $actual_errfile"
        log "Actual valgrind logs stored in: $actual_valgrindfile"
        mkdir -p "$tests_dir/expected"
        mkdir -p "$tests_dir/actual"
        err=0
        cmd="$cmd" /bin/bash -c "$test_cmd" >"$actual_outfile" 2>"$actual_errfile" || err="$?"
        log "Actual exit code: $err"
        print_stdout() {
            log "Stdout was:"
            echo "$h3" >&2
            cat "$actual_outfile" >&2
            echo "$h3" >&2
        }
        print_stderr() {
            log "Stderr was:"
            echo "$h3" >&2
            cat "$actual_errfile" >&2
            echo "$h3" >&2
        }
        test "$err" = "$expected_err" || {
            errlog "FAIL: unexpected exit code (expected $expected_err, got $err)"
            if test "$verbose" = true
            then print_stdout
            fi
            print_stderr
            : $(( fails++ ))
            continue
        }

        if test "$verbose" = true
        then
            print_stdout
            print_stderr
        fi

        if test "$update" = true
        then
            log "Updating $expected_outfile from $actual_outfile..."
            cp "$actual_outfile" "$expected_outfile"
            log "Updating $expected_errfile from $actual_errfile..."
            cp "$actual_errfile" "$expected_errfile"
        elif ! test -f "$expected_outfile"
        then
            errlog "FAIL: Missing file: $expected_outfile"
            : $(( fails++ ))
        elif ! test -f "$expected_errfile"
        then
            errlog "FAIL: Missing file: $expected_errfile"
            : $(( fails++ ))
        else
            log "Actual vs expected output:"
            if diff "$actual_outfile" "$expected_outfile"
            then
                log "OK!"
            else
                errlog "FAIL: actual output didn't match expected output (see diff above)"
                : $(( fails++ ))
            fi
            log "Actual vs expected stderr:"
            if diff "$actual_errfile" "$expected_errfile"
            then
                log "OK!"
            else
                errlog "FAIL: actual stderr didn't match expected stderr (see diff above)"
                : $(( fails++ ))
            fi
        fi
    done <"$tests_file"
done

if test "$list_tests" = true
then
    exit 0
fi

echo >&2
echo "$h1" >&2
log "Tests passed: $(( total - fails )) / $total"

if test "$fails" = 0
then
    log "Test suite OK!"
else
    errlog "Test suite FAIL"
    exit 1
fi
