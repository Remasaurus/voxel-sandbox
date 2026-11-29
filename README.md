# voxel-sandbox

Sanbox with voxels that follow automaton logic

## Building

```shell
mkdir build
cd build
cmake -DCMAKE_BUILD_TYPE=Release .. # For release mode. Default is Debug
make -j
```

## Usage

```shell
./voxel-sandbox
```
### For wsl:
GALLIUM_DRIVER=d3d12 MESA_D3D12_DEFAULT_ADAPTER_NAME=NVIDIA ./voxel-sandbox 

### For windows:
cmake -G "MinGW Makefiles" ..