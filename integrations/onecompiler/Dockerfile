FROM debian:stable-slim AS build
RUN apt-get update && apt-get install -y --no-install-recommends build-essential ca-certificates && rm -rf /var/lib/apt/lists/*
WORKDIR /src
COPY compiler/ ./compiler/
RUN cc -std=c11 -O2 -Wall -Wextra compiler/main.c -lm -o /usr/local/bin/bal

FROM debian:stable-slim
COPY --from=build /usr/local/bin/bal /usr/local/bin/bal
WORKDIR /workspace
ENTRYPOINT ["/usr/local/bin/bal"]
