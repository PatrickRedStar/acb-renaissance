#!/usr/bin/env bash
# Remove ACB Renaissance and bring back the files it replaced. See install.sh.
exec "$(dirname "$(readlink -f "$0")")/install.sh" --uninstall "$@"
