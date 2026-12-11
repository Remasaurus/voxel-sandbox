Because we use c++23 we can not build it normally on the labpcs because we need gcc-16
it is also adviced to put this in the /local/<YOUR_STUDENT_NUMBER>/ file because of the limited /home storage

```
cd /local/<YOUR_STUDENT_NUMBER>
git clone https://github.com/Remasaurus/voxel-sandbox.git
cd voxel-sandbox/
```

```
mkdir -p ~/.config/containers
mkdir -p "/local/<YOUR_STUDENT_NUMBER>/containers/storage"
```

```
cat > ~/.config/containers/storage.conf <<EOF
[storage]
driver = "overlay"
graphroot = "/local/<YOUR_STUDENT_NUMBER>/containers/storage"
runroot = "/run/user/$(id -u)/containers"

[storage.options.overlay]
ignore_chown_errors = "true"
EOF

EOF
```

```
podman build --progress=plain -t voxel-build . 2>&1 | tee build.log
```
Once that finishes run
```
podman run -it --rm -v "$PWD":/workspace voxel-build
```
then inside the container run:

DEBUG:
```
cmake -S . -B build -DCMAKE_C_COMPILER=gcc-16 -DCMAKE_CXX_COMPILER=g++-16 -DCMAKE_EXE_LINKER_FLAGS="-static-libstdc++ -static-libgcc"
cmake --build build -j
```

RELEASE:
```
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DCMAKE_C_COMPILER=gcc-16 -DCMAKE_CXX_COMPILER=g++-16 -DCMAKE_EXE_LINKER_FLAGS="-static-libstdc++ -static-libgcc"
cmake --build build -j
```
RUN outside container:
```
cd build
./voxel-sandbox
```
