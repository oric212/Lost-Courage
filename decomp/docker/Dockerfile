# The build environment: ee-gcc is a 32-bit Linux program, so it needs the i386 C library; the assembler needs glibc 2.38.
FROM ubuntu:24.04
RUN dpkg --add-architecture i386 \
 && apt-get update \
 && apt-get install -y --no-install-recommends libc6:i386 ninja-build python3 python3-pip \
 && rm -rf /var/lib/apt/lists/*
RUN pip3 install --no-cache-dir --break-system-packages "splat64[mips]==0.50.0"
COPY ee-gcc2.96 /opt/ee-gcc
WORKDIR /bt2
