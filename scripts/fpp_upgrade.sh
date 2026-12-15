#!/bin/bash
set -e

# fpp-arcade upgrade script: FPP runs this, rather than fpp_install.sh, after
# pulling a new version.

BASEDIR=$(dirname $0)
cd $BASEDIR
cd ..
make

# FPP 10.3 and later load the new library into fppd once this finishes, and
# say so with FPP_RELOADS_PLUGIN=1. Older FPP leaves fppd running the old one
# until it restarts, while the settings page and the commands already expect
# the new one. Ask for a restart there.
if [ "${FPP_RELOADS_PLUGIN}" != "1" ]; then
    set +e
    FPPDIR=${FPPDIR:-/opt/fpp}
    . ${FPPDIR}/scripts/common
    setSetting restartFlag 1
fi
exit 0
