FROM ubuntu:24.04

ARG UID=1000
ARG GID=1000

ENV DEBIAN_FRONTEND=noninteractive

RUN apt-get update && apt-get install -y --no-install-recommends \
        build-essential clang lld gdb valgrind \
        python3 cloc bear git ca-certificates \
    && rm -rf /var/lib/apt/lists/*

RUN userdel -r ubuntu 2>/dev/null || true \
    && groupadd -o -g $GID qds \
    && useradd -o -m -u $UID -g $GID -s /bin/bash qds

USER qds
WORKDIR /qds
CMD ["bash"]
