# Picolibc for RISC-Wind

本仓库是面向[RISC-Wind](https://github.com/starwindv/risc-wind)的[picolibc](https://github.com/picolibc/picolibc)移植
只保留 Wind 架构后端. 
其他架构的上游实现和通用说明见原版文档 [`PICOLIBC_README`](PICOLIBC_README.md). 

## Wind 后端组成

- `libc/machine/wind/`: `setjmp`/`longjmp`、软浮点运行时 (f32/f64/f128) 及编译辅助头文件
- `libos/semihost/machine/wind/`: 终端 MMIO 输出、时钟/时间接口、`_exit` (`HALT`) 
- `picocrt/machine/wind/`: 启动代码, 负责清零 BSS、初始化数组并调用 `main`
- `scripts/windcc.py`: C 编译器驱动 (clang → LLVM IR → `windllc-llvm` → `windasm`) 
- `scripts/wind-ar.py` / `scripts/wind-nm.py`: 归档与符号检查工具
- `scripts/wind.ld`: Wind 程序默认链接脚本
- `scripts/cross-wind.txt`: Meson 交叉配置文件

## 前置条件

需要先构建 Wind 主仓库中的工具链, 确保存在: 

- `build/windasm.exe`
- `build/windld.exe`
- `Compiler/llvm/build/windllc-llvm.exe`

另外需要: 

- Python 3
- Clang (用于生成 LLVM IR) 
- `llvm-ar` 或 `ar`
- Meson 与 Ninja

## 构建 picolibc

在 picolibc 源码根目录执行 (构建目录放在同级 `../picolibc-build`) : 

```powershell
meson setup ../picolibc-build --cross-file scripts/cross-wind.txt -Dmultilib=false -Dtests=false -Dthread-local-storage=false -Datomic-ungetc=false -Derrno-function=false -Dsemihost=true -Dos-fallback=true -Dformat-default=double -Dio-long-long=true -Dio-c99-formats=true -Dio-float-exact=true -Dpicolibc-export=false
ninja -C ../picolibc-build
```

构建产物为 `../picolibc-build/libc.a`、`libsemihost.a`、`libos-fallback.a` 等, 同时生成 `picocrt/crt0-semihost.o`. 

工具查找可通过以下环境变量覆盖: 

| 环境变量              | 作用                                                  |
|-----------------------|-------------------------------------------------------|
| `WIND_ROOT`           | Wind 仓库根目录                                       |
| `WIND_CLANG`          | clang 路径                                            |
| `WIND_LLVM_WINDLLC`   | `windllc-llvm` 路径                                   |
| `WIND_WINDASM`        | `windasm` 路径                                        |
| `WIND_WINDLD`         | `windld` 路径                                         |
| `WIND_AR`             | `llvm-ar`/`ar` 路径                                   |
| `WIND_PICOLIBC_BUILD` | picolibc 构建目录 (默认自动寻找同级 `picolibc-build`) |
| `WIND_LDSCRIPT`       | 自定义链接脚本 (默认 `scripts/wind.ld`)               |

## 编译并链接程序

示例 `hello.c`: 

```c
#include <stdio.h>

int main(void)
{
    printf("Hello, Wind picolibc! %d %.2f\n", 42, 3.14);
    return 0;
}
```

在 picolibc 源码根目录编译、链接: 

```powershell
python scripts/windcc.py -I ../picolibc-build -I libc/include -I . -O2 -c hello.c -o hello.o
python scripts/windcc.py -o hello.img hello.o -e _start
```

多文件程序先分别编译为 `.o`, 再一起传给链接命令: 

```powershell
python scripts/windcc.py -I ../picolibc-build -I libc/include -I . -O2 -c a.c -o a.o
python scripts/windcc.py -I ../picolibc-build -I libc/include -I . -O2 -c b.c -o b.o
python scripts/windcc.py -o app.img a.o b.o -e _start
```

`windcc.py` 链接时默认使用 `scripts/wind.ld`, 并自动加入 `crt0-semihost.o`、`libc.a`、`libsemihost.a` 和 `libos-fallback.a`. 输出是 Wind 镜像 `RWINDIMG`, 不是 ELF. 

关于生成可运行镜像并运行, 请查阅 Wind 仓库的说明内容

## 运行时说明

- 终端输出通过 MMIO `0x10000000` 写入, `printf`/`puts`/`write` 等直接生效
- `main` 返回后经 `exit` 调用 `_exit`, 最终执行 `HALT`
- 时间接口读取 Wind 时钟 MMIO (`0x10001000`) 
- 浮点运算由 `libc/machine/wind/softfloat_core.c` 提供, 不需要 FPU (因为没有); `long double` 为 IEEE binary128
- `fork`/`execve`/`waitpid`/终端控制等 POSIX 接口在裸机环境下返回 `ENOSYS` 或 `ENOTTY`
