#!/usr/bin/env bash
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
PROJECT_DIR="$(cd "${SCRIPT_DIR}/.." && pwd)"
UPROJECT_PATH="${PROJECT_DIR}/TinySimCesiumViewer.uproject"

REGEN=0
ENGINE_ROOT=""

while [[ $# -gt 0 ]]; do
    case "$1" in
        --regen)
            REGEN=1
            shift
            ;;
        --engine-root)
            ENGINE_ROOT="${2:-}"
            if [[ -z "${ENGINE_ROOT}" ]]; then
                echo "Missing value for --engine-root"
                exit 1
            fi
            shift 2
            ;;
        -h|--help)
            echo "Usage: tools/open_ue.sh [--regen] [--engine-root /path/to/UE_5.x]"
            exit 0
            ;;
        *)
            echo "Unknown argument: $1"
            echo "Usage: tools/open_ue.sh [--regen] [--engine-root /path/to/UE_5.x]"
            exit 1
            ;;
    esac
done

if [[ ! -f "${UPROJECT_PATH}" ]]; then
    echo "Could not find project file: ${UPROJECT_PATH}"
    exit 1
fi

if [[ -z "${ENGINE_ROOT}" ]]; then
    mapfile -t ENGINE_CANDIDATES < <(ls -d "/Users/Shared/Epic Games"/UE_* 2>/dev/null | sort -V)
    if [[ ${#ENGINE_CANDIDATES[@]} -eq 0 ]]; then
        echo "Could not auto-find Unreal under /Users/Shared/Epic Games/UE_*"
        echo "Use --engine-root /full/path/to/UE_5.x"
        exit 1
    fi
    ENGINE_ROOT="${ENGINE_CANDIDATES[-1]}"
fi

EDITOR_BIN="${ENGINE_ROOT}/Engine/Binaries/Mac/UnrealEditor.app/Contents/MacOS/UnrealEditor"
GEN_PROJECTS_SH="${ENGINE_ROOT}/Engine/Build/BatchFiles/Mac/GenerateProjectFiles.sh"

if [[ ! -x "${EDITOR_BIN}" ]]; then
    echo "UnrealEditor binary missing: ${EDITOR_BIN}"
    exit 1
fi

if [[ ${REGEN} -eq 1 ]]; then
    if [[ ! -x "${GEN_PROJECTS_SH}" ]]; then
        echo "GenerateProjectFiles script missing: ${GEN_PROJECTS_SH}"
        exit 1
    fi
    echo "Regenerating project files..."
    "${GEN_PROJECTS_SH}" -project="${UPROJECT_PATH}" -game -engine
fi

echo "Launching Unreal Editor from: ${ENGINE_ROOT}"
exec "${EDITOR_BIN}" "${UPROJECT_PATH}"
