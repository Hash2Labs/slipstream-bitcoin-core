# syntax=docker/dockerfile:1.4

FROM debian:bookworm

ENV DEBIAN_FRONTEND=noninteractive

ARG BITCOIN_CORE_TAG=master
ARG CORES=2

RUN apt-get update \
    && apt-get install -y \
    cmake \
    build-essential \
    git \
    curl \
    libtool \
    autotools-dev \
    automake \
    pkg-config \
    bsdmainutils \
    python3 \
    libevent-dev \
    libboost-dev \
    libsqlite3-dev \
    libminiupnpc-dev \
    libnatpmp-dev \
    libzmq3-dev \
    libcapnp-dev \
    capnproto \
    openssh-client \
    && rm -rf /var/lib/apt/lists/*

WORKDIR /workspace

# Secure clone using SSH mount
RUN --mount=type=ssh \
    mkdir -p -m 0700 ~/.ssh && \
    ssh-keyscan github.com >> ~/.ssh/known_hosts

RUN --mount=type=ssh \
    git clone git@github.com:Hash2Labs/slipstream-bitcoin-core.git bitcoin_core \
    && cd bitcoin_core \
    && git checkout ${BITCOIN_CORE_TAG} \
    && cmake -B build \
    && cmake --build build -j${CORES}

RUN cp /workspace/bitcoin_core/build/bin/bitcoind /usr/local/bin/

CMD ["/bin/bash"]
