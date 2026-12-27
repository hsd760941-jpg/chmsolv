FROM ghcr.io/therainbowphoenix/gint-docker:main AS builder

WORKDIR /work
COPY . /work

RUN if command -v gcc >/dev/null 2>&1; then \
        gcc -std=c11 -Wall -Wextra -Werror -Wstack-usage=512 -Isrc tests/test_chmsolv.c src/formulas.c src/numfmt.c -lm -o /tmp/test_chmsolv && /tmp/test_chmsolv; \
    fi \
    && rm -rf build-cg \
    && fxsdk build-cg \
    && test -f CHMSOLV.g3a \
    && (sh-elf-size build-cg/chmsolv || true) \
    && ls -lh CHMSOLV.g3a

FROM scratch AS export
COPY --from=builder /work/CHMSOLV.g3a /CHMSOLV.g3a
