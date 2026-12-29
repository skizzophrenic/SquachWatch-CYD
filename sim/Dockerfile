# Toolchain only: the source is bind-mounted at runtime (see compose.yaml),
# so firmware edits never need an image rebuild.
FROM ubuntu:24.04

# g++ and make stay in the image because the GUI's Rebuild button runs make.
RUN apt-get update \
 && apt-get install -y --no-install-recommends g++ make python3 \
 && rm -rf /var/lib/apt/lists/*

ENV PYTHONUNBUFFERED=1 \
    PYTHONDONTWRITEBYTECODE=1 \
    SQUACHSIM_PORT=8420

WORKDIR /work/sim
EXPOSE 8420

CMD ["sh", "-c", "make -j$(nproc) && exec python3 gui.py"]
