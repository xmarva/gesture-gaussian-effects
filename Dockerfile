# Моделям нужен OpenCV 4.10+, в Ubuntu 22.04 и 24.04 он старее
FROM ubuntu:26.04

ENV DEBIAN_FRONTEND=noninteractive

RUN apt-get update && apt-get install -y --no-install-recommends \
    build-essential \
    ca-certificates \
    cmake \
    curl \
    libopencv-dev \
    libgtest-dev \
    && rm -rf /var/lib/apt/lists/*

WORKDIR /app

# Модели для распознавания кисти
COPY download_models.sh .
RUN ./download_models.sh

COPY . .

# Сборка проекта
RUN mkdir -p build && cd build && \
    cmake .. -DCMAKE_BUILD_TYPE=Release && \
    make -j$(nproc)

ENTRYPOINT ["./build/MagicSplats"]
