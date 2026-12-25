#!/bin/bash
# SDK macOS 15 tidak lagi memuat usr/local/libexec/availability.pl; build.sh menaruhnya di $FAKEROOT (dari AvailabilityVersions).
set -e
: "${FAKEROOT:?FAKEROOT harus diekspor oleh build.sh}"
sed -i.bak "s|\${SDKROOT}/usr/local/libexec/availability.pl|${FAKEROOT}/usr/local/libexec/availability.pl|g" bsd/sys/make_symbol_aliasing.sh
grep -n 'availability.pl' bsd/sys/make_symbol_aliasing.sh | head -3
