#!/usr/bin/env bash
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
PROJECT_DIR="$(cd "${SCRIPT_DIR}/.." && pwd)"
UPROJECT_PATH="${PROJECT_DIR}/TinySimCesiumViewer.uproject"
TARGET="TinySimCesiumViewerEditor"
PLATFORM="Mac"
CONFIGURATION="Development"

CLEAN=0
BUILD_SH_PATH=""

while [[ $# -gt 0 ]]; do
    case "$1" in
        --clean)
            CLEAN=1
            shift
            ;;
        --engine)
            BUILD_SH_PATH="${2:-}"
            if [[ -z "${BUILD_SH_PATH}" ]]; then
                echo "Missing value for --engine"
                exit 1
            fi
            shift 2
            ;;
        -h|--help)
            echo "Usage: tools/rebuild.sh [--clean] [--engine /path/to/Build.sh]"
            exit 0
            ;;
        *)
            echo "Unknown argument: $1"
            echo "Usage: tools/rebuild.sh [--clean] [--engine /path/to/Build.sh]"
            exit 1
            ;;
    esac
done

if [[ ! -f "${UPROJECT_PATH}" ]]; then
    echo "Could not find project file: ${UPROJECT_PATH}"
    exit 1
fi

if [[ -z "${BUILD_SH_PATH}" ]]; then
    mapfile -t BUILD_CANDIDATES < <(ls -d "/Users/Shared/Epic Games"/UE_*/Engine/Build/BatchFiles/Mac/Build.sh 2>/dev/null | sort -V)
    if [[ ${#BUILD_CANDIDATES[@]} -eq 0 ]]; then
        echo "Could not auto-find Unreal Build.sh under /Users/Shared/Epic Games/UE_*/..."
        echo "Use --engine /full/path/to/Build.sh"
        exit 1
    fi
    BUILD_SH_PATH="${BUILD_CANDIDATES[-1]}"
fi

if [[ ! -x "${BUILD_SH_PATH}" ]]; then
    echo "Build script is not executable or missing: ${BUILD_SH_PATH}"
    exit 1
fi

if [[ ${CLEAN} -eq 1 ]]; then
    echo "Cleaning Binaries and Intermediate..."
    rm -rf "${PROJECT_DIR}/Binaries" "${PROJECT_DIR}/Intermediate"
fi

echo "Using Unreal build script: ${BUILD_SH_PATH}"
"${BUILD_SH_PATH}" "${TARGET}" "${PLATFORM}" "${CONFIGURATION}" "${UPROJECT_PATH}"
