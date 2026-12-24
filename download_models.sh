#!/bin/bash
# Скачивает модели MediaPipe Hands в формате ONNX из OpenCV Zoo (лицензия Apache 2.0)
set -euo pipefail
cd "$(dirname "$0")"

# Версия закреплена, контрольные суммы проверяются
ZOO_COMMIT="48b10fa505aeb51fbd127fc60a5c660040e823b7"
MODEL_URL="https://media.githubusercontent.com/media/opencv/opencv_zoo/${ZOO_COMMIT}/models"
MODEL_DIR="models"

sha256() {
    if command -v sha256sum >/dev/null; then sha256sum "$1"; else shasum -a 256 "$1"; fi | cut -d' ' -f1
}

download_model() {
    local name=$1 expected=$2
    local output="${MODEL_DIR}/${name}_2023feb.onnx"

    if [ -f "$output" ] && [ "$(sha256 "$output")" = "$expected" ]; then
        echo "${name}: already downloaded"
        return
    fi
    echo "Downloading ${name}..."
    curl -fL --retry 3 -sS "${MODEL_URL}/${name}/${name}_2023feb.onnx" -o "${output}.part"
    if [ "$(sha256 "${output}.part")" != "$expected" ]; then
        rm -f "${output}.part"
        echo "Checksum mismatch for ${name}" >&2
        exit 1
    fi
    mv "${output}.part" "$output"
}

mkdir -p "$MODEL_DIR"
download_model palm_detection_mediapipe 78ff51c38496b7fc8b8ebdb6cc8c1abb02fa6c38427c6848254cdaba57fcce7c
download_model handpose_estimation_mediapipe db0898ae717b76b075d9bf563af315b29562e11f8df5027a1ef07b02bef6d81c
echo "Models are in ${MODEL_DIR}/"
