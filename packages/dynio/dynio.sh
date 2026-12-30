#!/bin/sh
exec env PYTHONPATH=/usr/lib/dynio /usr/bin/python3 -B -c 'from dynio.cli import main; main()' "$@"
