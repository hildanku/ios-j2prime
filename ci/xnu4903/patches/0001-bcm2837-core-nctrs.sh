#!/bin/bash
# kpc.h memakai CORE_NCTRS yang hanya didefinisikan untuk SoC Apple; BCM2837 (Cortex-A53) tidak punya.
# Cortex-A53 PMU: 6 counter (+ cycle counter). Dipakai juga oleh port MT6737T.
set -e
sed -i.bak 's/^#define NO_ECORE 1$/#define NO_ECORE 1\n#define CORE_NCTRS 6/' pexpert/pexpert/arm64/BCM2837.h
grep -n CORE_NCTRS pexpert/pexpert/arm64/BCM2837.h
