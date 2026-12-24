#!/usr/bin/env bash

# Requests for a checksum which wait for the checksum jobs of the server. The
# name of a file gives the time in seconds which its checksum takes and the
# checksum, see checksum-jobs.sh. The server runs one job at a time.

load ../setup/server.bash

# shellcheck disable=SC2034 # BATS reads it
BATS_TEST_TIMEOUT=120

setup_file() {
    require_plugin libXrdHttp
    require_commands curl
}

setup() {
    start_server http.cfg checksum-jobs.cfg
}

teardown() {
    stop_servers
}

# digest <time limit> <file>: print the checksum of the file from the server
digest() {
    curl -sS -I --max-time "$1" -H 'Want-Digest: adler32' "$SERVER_HTTP/$2" |
        tr -d '\r' | sed -n 's/^Digest: adler32=//p'
}

# The number of requests which the server let wait, for a checksum or for a slot
queued() {
    grep -cE 'Bridge (waiting for resp|delaying request)' "$SERVER_LOG" || true
}

# queued_above <n>: succeed when the server let more than n requests wait
queued_above() {
    (( $(queued) > $1 ))
}

# request <time limit> <file>...
#
# Request the checksum of all files in the given order, each on its own
# connection, write each result to the file <file>.out, and wait for all. Send
# a request only when the server has put the one before into its queue.
request() {
    local limit=$1 file count pids=()
    shift
    for file in "$@"; do
        touch "$SERVER_DATA/$file"
        count=$(queued)
        digest "$limit" "$file" > "$BATS_TEST_TMPDIR/$file.out" 2>/dev/null 3>&- 4>&- &
        pids+=($!)
        wait_for 10 queued_above "$count"
    done
    # without arguments, wait also waits for the timeout process of BATS
    wait "${pids[@]}" || true
}

# Check that each file got its own checksum
assert_digests() {
    local file
    for file in "$@"; do
        assert_equal "$file: $(<"$BATS_TEST_TMPDIR/$file.out")" "$file: ${file#*-}"
    done
}

# The first three jobs end in the order of their slots. The next three jobs
# then get the slots in the reverse order. Thus the job in the highest slot
# ends while two jobs in lower slots wait, and both must still run.
@test "a waiting checksum job runs after the job in the highest slot ends" {
    request 20 2-00000001 2-00000002 2-00000003
    assert_digests 2-00000001 2-00000002 2-00000003

    request 20 2-00000004 2-00000005 2-00000006
    assert_digests 2-00000004 2-00000005 2-00000006
}

@test "many checksum requests at once do not wait for a free slot" {
    local files=() i
    for i in {10..21}; do
        files+=("0.4-000000$i")
    done

    request 20 "${files[@]}"
    assert_digests "${files[@]}"
}
