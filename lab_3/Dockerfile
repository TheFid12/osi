FROM gcc:14-bookworm AS build

WORKDIR /src
COPY main.c CMakeLists.txt ./

RUN apt-get update \
    && apt-get install -y --no-install-recommends cmake \
    && cmake -S . -B build -DCMAKE_BUILD_TYPE=Release \
    && cmake --build build --parallel \
    && strip build/lab3

FROM debian:bookworm-slim

COPY --from=build /src/build/lab3 /usr/local/bin/lab3
ENTRYPOINT ["/usr/local/bin/lab3"]