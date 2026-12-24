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

# A connection which waits for a checksum has no other activity, thus the
# server must look for the end of the connection.
@test "the server closes the connection of a client which left during a checksum" {
    request 1 25-00000001
    wait_for 20 grep -q 'client disconnected' "$SERVER_LOG"
    run ! grep -q 'jobXeq.*completed' "$SERVER_LOG"
}

# The next client gets the descriptor and the link object of the client which
# left. The checksum for the first client then ends first.
@test "a client does not get the checksum for a client which left before" {
    request 1 18-00000001
    wait_for 16 grep -q 'client disconnected' "$SERVER_LOG"

    request 40 1-00000002
    assert_digests 1-00000002
}

# Several clients connect while the checksum for the client which left still
# runs, so that one of them gets its descriptor and link object. A single new
# client may get another descriptor.
@test "no client gets the checksum of another file after a descriptor is reused" {
    local files=() i
    for i in {30..37}; do
        files+=("0.2-000000$i")
    done

    request 1 18-00000001
    wait_for 16 grep -q 'client disconnected' "$SERVER_LOG"

    request 40 "${files[@]}"
    assert_digests "${files[@]}"
}

# The client of a waiting job leaves before the job starts. When the running
# job ends, no other job may be stuck behind the one without a client.
@test "a waiting checksum job without a client does not block later jobs" {
    local running
    touch "$SERVER_DATA/16-00000001"
    digest 40 16-00000001 > "$BATS_TEST_TMPDIR/16-00000001.out" 2>/dev/null 3>&- 4>&- &
    running=$!
    wait_for 10 queued_above 0

    request 1 1-00000002
    wait_for 14 grep -q 'client disconnected' "$SERVER_LOG"
    wait "$running"
    assert_digests 16-00000001

    request 20 1-00000003
    assert_digests 1-00000003
}
