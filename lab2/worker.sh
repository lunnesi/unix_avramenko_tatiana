#!/bin/sh

DATA_DIR=${DATA_DIR:-/shared}

if ! mkdir -p "$DATA_DIR"; then
    echo "Error: cannot create data directory" >&2
    exit 1
fi

container_id=$(cat /proc/sys/kernel/random/uuid) || exit 1
file_number=0

active_file=""

exec 9>>"$DATA_DIR/.lock" || exit 1

cleanup()
{
    
    if [ -n "$active_file" ]; then
        flock -x 9 || return

        rm -f "$active_file"
        active_file=""

        flock -u 9
    fi
}


trap 'cleanup' 0

trap 'exit 0' HUP INT TERM

while :
do
    flock -x 9 || exit 1

    index=1

    while :
    do
        name=$(printf '%03d' "$index")
        candidate_file="$DATA_DIR/$name"

        if (set -C; : > "$candidate_file") 2>/dev/null; then
            active_file="$candidate_file"
            file_number=$((file_number + 1))
            
            if ! printf 'Container ID: %s\nFile number: %s\n' \
                "$container_id" "$file_number" > "$candidate_file"; then
                rm -f "$candidate_file"
                active_file=""
                flock -u 9
                echo "Error: cannot write to file $name" >&2
                exit 1
            fi
            break

        elif [ -e "$candidate_file" ]; then

            index=$((index + 1))

        else
            flock -u 9
            echo "Error: cannot create file $candidate_file" >&2
            exit 1
        fi
    done

    flock -u 9 || exit 1

    printf 'Container %s created file %s\n' "$container_id" "$name"

    sleep 1

    flock -x 9 || exit 1

    rm -f "$active_file"
    active_file=""

    flock -u 9 || exit 1


    printf 'Container %s removed file %s\n' "$container_id" "$name"

    sleep 1
done
