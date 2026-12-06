FROM ubuntu:24.04 AS build
RUN apt-get update && apt-get install -y --no-install-recommends cmake g++ make \
    && rm -rf /var/lib/apt/lists/*
WORKDIR /src
COPY CMakeLists.txt .
COPY includes/ includes/
COPY src/ src/
COPY third_party/ third_party/
RUN cmake -S . -B /build -DCMAKE_BUILD_TYPE=Release \
    && cmake --build /build --parallel 2

FROM ubuntu:24.04 AS store
COPY --from=build /build/file_store /usr/local/bin/file_store
ENTRYPOINT ["file_store"]
CMD ["/data/artifacts"]

FROM ubuntu:24.04 AS analysis
COPY --from=build /build/file_analysis /usr/local/bin/file_analysis
ENTRYPOINT ["file_analysis"]
CMD ["http://store:8081", "/data/reports"]

FROM ubuntu:24.04 AS gateway
COPY --from=build /build/server /build/client /usr/local/bin/
ENTRYPOINT ["server"]
CMD ["http://store:8081", "http://analysis:8082"]
