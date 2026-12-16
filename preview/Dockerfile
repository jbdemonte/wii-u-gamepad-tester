FROM debian:bookworm-slim@sha256:e67eeead736ff7bbe258ef088bff683635c561b1fcfefad0806c1df4ab49ce0e
RUN apt-get update && apt-get install -y --no-install-recommends g++ make cmake pkg-config libsdl2-dev libsdl2-ttf-dev fonts-noto-cjk libpng-dev && apt-get clean
ENV SDL_VIDEODRIVER=dummy
