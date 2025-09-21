FROM debian:12

RUN apt-get update && apt-get install -y \
    build-essential \
    gcc \
    g++ \
    make \
    cmake \
    liburing-dev \
    liburing2 \
    strace \
    vim \
    netcat-openbsd \
    && rm -rf /var/lib/apt/lists/*

WORKDIR /app

COPY . /app/

RUN make clean && make all

CMD ["/bin/bash"]