FROM devkitpro/devkitppc:20261102 AS final

RUN git clone --recursive https://github.com/yawut/libromfs-wiiu --single-branch && \
    cd libromfs-wiiu && \
    git checkout 399d62cc77a18bfb861a748f0cb5022eb2928687 && \
    make -j$(nproc) && \
    make install && \
    cd .. && \
    rm -rf libromfs-wiiu

WORKDIR /project
