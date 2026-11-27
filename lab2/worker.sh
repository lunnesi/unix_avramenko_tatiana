#!/bin/sh

DATA_DIR=${DATA_DIR:-/shared}
mkdir -p "$DATA_DIR"

container_id=$(cat /proc/sys/kernel/random/uuid)
file_number=0

exec 9>>"$DATA_DIR/.lock"

while :
do
    flock -x 9 || exit 1

    index=1
    while :
    do
        name=$(printf '%03d' "$index")
        current_file="$DATA_DIR/$name"

        if (set -C; : > "$current_file") 2>/dev/null; then
            break
        fi

        index=$((index + 1))
    done

    flock -u 9 || exit 1

    file_number=$((file_number + 1))

    printf 'Container ID: %s\nFile number: %s\n' "$container_id" "$file_number" > "$current_file"
    printf 'Container %s created file %s\n' "$container_id" "$name"

    sleep 1

    flock -x 9 || exit 1
    rm -f "$current_file"
    flock -u 9 || exit 1

    printf 'Container %s removed file %s\n' "$container_id" "$name"

    sleep 1
done
