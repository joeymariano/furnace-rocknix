# Runs Furnace without a real screen, for the tests. Built on top of the image that
# build.sh makes, so it's the same Linux the program was compiled on.
FROM furnace-rocknix-build
RUN apt-get update && apt-get install -y --no-install-recommends \
  xvfb imagemagick libgl1-mesa-dri libegl1 libgles2 \
  python3 python3-pytest python3-pytest-xdist python3-numpy rsync \
  && rm -rf /var/lib/apt/lists/*
COPY pretend_pad.c /tests/
RUN gcc -shared -fPIC -o /tests/pretend_pad.so /tests/pretend_pad.c -lSDL2 -lpthread -ldl
