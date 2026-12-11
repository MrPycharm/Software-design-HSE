FROM debian:bookworm-slim AS build
RUN apt-get update && apt-get install -y --no-install-recommends \
    g++ libsqlite3-dev curl ca-certificates && rm -rf /var/lib/apt/lists/*
WORKDIR /src
RUN curl -fsSL https://raw.githubusercontent.com/yhirose/cpp-httplib/v0.15.3/httplib.h -o httplib.h && \
    curl -fsSL https://github.com/nlohmann/json/releases/download/v3.11.3/json.hpp -o json.hpp
COPY analyze/main.cpp .
RUN g++ -std=c++17 -O2 -pthread main.cpp -lsqlite3 -o analyze

FROM debian:bookworm-slim
RUN apt-get update && apt-get install -y --no-install-recommends libsqlite3-0 && rm -rf /var/lib/apt/lists/*
COPY --from=build /src/analyze /app/analyze
EXPOSE 8082
CMD ["/app/analyze"]