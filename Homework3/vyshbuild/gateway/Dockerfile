FROM debian:bookworm-slim AS build
RUN apt-get update && apt-get install -y --no-install-recommends \
    g++ curl ca-certificates && rm -rf /var/lib/apt/lists/*
WORKDIR /src
RUN curl -fsSL https://raw.githubusercontent.com/yhirose/cpp-httplib/v0.15.3/httplib.h -o httplib.h && \
    curl -fsSL https://github.com/nlohmann/json/releases/download/v3.11.3/json.hpp -o json.hpp
COPY gateway/main.cpp .
RUN g++ -std=c++17 -O2 -pthread main.cpp -o gateway

FROM debian:bookworm-slim
COPY --from=build /src/gateway /app/gateway
EXPOSE 8080
CMD ["/app/gateway"]