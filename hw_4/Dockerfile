FROM debian:bookworm-slim AS build
RUN apt-get update && apt-get install -y --no-install-recommends \
    pkg-config cmake g++ make libsqlitecpp-dev libcpp-httplib-dev nlohmann-json3-dev libhiredis-dev
WORKDIR /app
COPY CMakeLists.txt .
COPY include include
COPY src src
RUN cmake -S . -B build -DCMAKE_BUILD_TYPE=Release && cmake --build build -j2

FROM debian:bookworm-slim AS service
RUN apt-get update && apt-get install -y --no-install-recommends \
    libsqlite3-0 libcpp-httplib0.11 libhiredis0.14 && rm -rf /var/lib/apt/lists/*
WORKDIR /data
COPY --from=build /app/build/orders /app/build/payments /usr/local/bin/

FROM nginx:alpine AS gateway
COPY nginx.conf /etc/nginx/conf.d/default.conf
