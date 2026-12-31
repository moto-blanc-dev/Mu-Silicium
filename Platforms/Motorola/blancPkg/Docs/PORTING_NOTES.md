# Motorola Razr Fold (`blanc` / XT2651-4) EDK2 (UEFI) 移植说明

基于主线 Linux 7.4 移植工程（`/home/mahoshojohcg/rzor_fold/`）与设备原厂固件（`BOOT.MXF.2.5.3-00312-KAANAPALI-1`，SM8845 / `alor` / `molokai`），使用 **Project Silicium (`Mu-Silicium`)** 完成 EDK2 UEFI 移植，内置 Android `super` 动态逻辑分区 EFI 识别驱动 `SuperLpDiskDxe`，重新使用纯矢量 SVG 绘制适配当前屏幕的 Project Renegade 启动 Logo，并已完成 **EDK2 → `super:esp` → `systemd-boot` → 主线 Linux 7.4 (`EFI_STUB`) + 外部 `initramfs-blanc.img` → Arch Linux** 全链路真机实测启动。

---

## 1. 硬件与平台配置概览

| 项目 | 配置值 / 来源 |
| :--- | :--- |
| 机型 / 代号 / SKU | Motorola Razr Fold / `blanc` / `XT2651-4` |
| SoC 平台 | Qualcomm SM8845 (Snapdragon 8 Gen 5) — 主线 `alor` / XBL `molokai` (`Silicon/Qualcomm/MolokaiPkg`) |
| 内存总量 | 16 GiB LPDDR5X（低 4G `0x80000000..0x100000000` + 高 14G `0x8_8000_0000..0xC_0000_0000`，实测 Linux 识别 `16043096K`） |
| 内存映射安全校验 | `Platforms/Motorola/blancPkg/Library/MemoryMapLib/MemoryMapLib.c` 共 65 项，对齐原厂 `xbl_config.elf` 内存/寄存器映射与主线 `alor-motorola-blanc.dts` 全部 21 处 no-map / Gunyah / TZ / PIL / ADSP / DBI_Dump / Ramoops 空洞（0 字节越界）；`DXE_Heap` 置于 `0xBE100000..0xD63D0000`（386.8 MiB） |
| UEFI 基址 / 栈 | `FD_Reserved @ 0xA7000000`、`UEFI_FD @ 0xA7100000` (3 MiB)、`PcdCPUCoresStackBase = 0xA760D000` (`0x40000`) |
| 主显示输出与旋转 | 内屏 8.09" CSOT NT37900 硬件连续帧缓冲 `0xFC800000` (`2484×2232` 32bpp `BGRX`，物理逆时针旋转 270°)。`blancPkg/Drivers/SimpleFbDxe` 与 `blancPkg/Library/FrameBufferSerialPortLib` 均实现了 **270° 旋转映射**（`hw_x = ly, hw_y = 2231 - lx`），对外提供正向竖屏 `2232×2484` GOP 与调试终端 |
| 控制台字号 | `blancPkg/Drivers/GraphicsConsoleDxe` 与 `FrameBufferSerialPortLib` 统一采用 **3x 字形缩放**（GOP 文本模式 `93×43`），`systemd-boot` 菜单与日志在 8.09" 内屏上清晰易读 |
| 嵌入主线 DTB | `Platforms/Motorola/blancPkg/FdtBlob/alor-motorola-blanc.dtb`（`DtPlatformDxe` 发布默认 FDT，同时 `systemd-boot` 通过 `devicetree /dtbs/alor-motorola-blanc.dtb` 加载） |
| Boot Image 格式 | Android Boot Image **Header v4**（`hdr_sz=1584`, `rsize=0`, `osv=0x0`），未压缩 ARM64 头（`text_offset=0x0`, `flags=0xa`, `ARMd`） |

---

## 2. 真机 Bring-up 关键修复与原厂 DXE 二进制补丁

由于 EDK2 从 `boot_a` 在原厂 ABL 调用 `ExitBootServices()` 之后启动，TZ/SOCCP 已锁定部分 SPMI 通道且 UFS 控制器已处于关停态，因此对 `blanc` 原厂 DXE 做了最小化、可逆的真机适配（原始未修改备份均保留为同目录 `*.orig`）：

1. **移除不适用/崩溃的驱动**：
   - 从 `blancPkg/Include/{APRIORI.inc,DXE.inc}` 移除 `CalibrationDxe.inf`（无 SLT 平台键时跳转空指针）与 `SdccDxe.inf`（`blanc` 无 microSD 卡槽）。
   - 补齐 Motorola 依赖的 `MotUtagsDxe`、`MotUtagsDictDxe`、`MotStorageDxe`、`MotBootFlagsDxe`（满足 `PmicDxeLa` 对 `BootFlagsLib` 的协议依赖）。
2. **`PmicDxeLa.efi` 补丁**（备份：`Binaries/blanc/QcomPkg/Drivers/PmicDxe/PmicDxeLa.efi.orig`）：
   - `0x16E8`：`bl 0x22554` → `mov w0, wzr`（跳过已被 TZ 锁定的 `sid=7, addr=0x2B4A` / `FAR=0x0C901808` 冷启动 SPMI 写）。
   - `0x156C`：`b 0x6a88` → `ret`（跳过 `ReadyToBoot` / `ExitBootServices` 阶段触发 `FAR=0x0C902E08` 的 `pm_exit_cleanup` SPMI 写）。
3. **`UFSDxe.efi` 补丁**（备份：`Binaries/blanc/QcomPkg/Drivers/UFSDxe/UFSDxe.efi.orig`）：
   - `0xDA9C`：`cbz w8, 0xdaa8` → `nop`（强制 `plat_cfg.skip_init = 0`，让 `UFSDxe` 完整执行 UFS 4.0 冷复位、PHY 校准、`DME_LINKSTARTUP`、`fDeviceInit` 与 Gear 初始化，消除 `ufs_error_log: 11/3b/55` 与 `0x28b`）。
4. **`MotUtagsDxe.efi` 补丁**（备份：`Binaries/blanc/MbmPkg/Core/Drivers/MotUtagsDxe/MotUtagsDxe.efi.orig`）：
   - `0x1940`：`mov w0, wzr; b 0x2554` → `ret`（跳过 `ExitBootServices` 末期在 `UFSDxe` 已停机后尝试向 UFS 回写 utags 导致的死等）。
5. **`MemoryMapLib.c` 补丁**：
   - 将 `DBI_Dump`（`0xBAE40000..0xBBD40000`）由 `NoHob` 改为 `AddMem, MEM_RES, UNCACHEABLE, Reserv, UNCACHED_UNBUFFERED_XN`，防止 `RamManagerDxe` 将该 15 MiB Gunyah/TZ 空洞错误暴露为 `EfiConventionalMemory`。
6. **`SuperLpDiskDxe.c` 补丁**：
   - 修复 `SuperLpSupported()` 重复探测时返回 `EFI_ALREADY_STARTED`。
7. **`CpuExceptionHandlerLib.c`（仅 DEBUG）**：
   - 在 `ASSERT` 前增加一行紧凑的 `FAULT %a+0x%x LR=%a+0x%x ESR=... FAR=...` 摘要（RELEASE 零开销）。

---

## 3. SVG 重绘 Project Renegade 启动 Logo

参考 `https://github.com/edk2-porting/edk2-msm8998` 的 Project Renegade 风格，使用纯矢量 SVG 重绘并适配正向 `2232×2484` 屏幕比例：

- **矢量源文件**：`assets/renegade_blanc_logo.svg`（画布 `680×860`）
- **生成位图**：`assets/BootLogo.bmp`（同步至 `Mu-Silicium/Platforms/Motorola/blancPkg/Resources/BootLogo.bmp`）

---

## 4. `super` 逻辑分区 ESP + `systemd-boot` + UEFI Linux 7.4 方案

由于 Motorola 锁定了物理 UFS GPT 分区表，本项目将 512 MiB FAT32 ESP 放入 `super`（`/dev/sde36`）内的 Android 动态逻辑分区 `esp`：

- **UEFI 识别驱动**：`Mu-Silicium/Platforms/Motorola/blancPkg/Drivers/SuperLpDiskDxe/`（实现 AOSP `liblp` v10.0/v10.2 解析与 FIPS 180-4 SHA-256 校验，将 `esp` 自动探测为 512B 扇区 FAT32 `EFI_BLOCK_IO_PROTOCOL` 子设备，供 `FatDxe` 与 `systemd-boot` 原生识别）。
- **UEFI Linux 7.4 内核与独立 initramfs 构建脚本**：`/home/mahoshojohcg/rzor_fold/build_blanc_7.4_efi.sh`
  - 开启 `CONFIG_EFI=y`、`CONFIG_EFI_STUB=y`、`CONFIG_EFIVAR_FS=y`、`CONFIG_DMI=y`、`CONFIG_BLK_DEV_DM=y`、`CONFIG_DM_LINEAR=y`、`CONFIG_VFAT_FS=y`、`CONFIG_BLANC_EARLY_FB=y`；关闭 `CONFIG_BLANC_FORCE_BUILTIN_DTB`，清空 `CONFIG_INITRAMFS_SOURCE` 生成外部 `/home/mahoshojohcg/rzor_fold/out/initramfs-blanc.img`。
  - 产物：`/home/mahoshojohcg/rzor_fold/out/{vmlinuz-linux-blanc,initramfs-blanc.img,alor-motorola-blanc.dtb}`。
- **`super` ESP 打包脚本**：`/home/mahoshojohcg/rzor_fold/edk2/build_super_esp.sh`
  - 生成 512 MiB FAT32 `/home/mahoshojohcg/rzor_fold/out/esp-blanc.img` 与稀疏镜像 `/home/mahoshojohcg/rzor_fold/out/super-blanc-efi.simg`，内含：
    - `/EFI/BOOT/BOOTAA64.EFI`、`/EFI/systemd/systemd-bootaa64.efi`
    - `/loader/loader.conf`（`default arch-blanc.conf`，`timeout 5`）
    - `/loader/entries/arch-blanc.conf`（默认项，含 `efi=noruntime acpi=off root=PARTLABEL=userdata rw ...`）
    - `/loader/entries/arch-blanc-earlyfb.conf`（开启 `blanc.fb=0xFC800000,2484,2232,2484,32` 屏幕内核早期日志）
    - `/loader/entries/arch-blanc-rescue.conf`（initramfs 救援 Shell）
    - `/vmlinuz-linux-blanc`、`/initramfs-blanc.img`、`/dtbs/alor-motorola-blanc.dtb`
- **Linux 内挂载维护 `super:esp`**：
  - 设备内已安装 `/usr/local/sbin/blanc-mount-esp.sh`（源码同步于 `/home/mahoshojohcg/rzor_fold/rootfs_overlay/usr/local/sbin/blanc-mount-esp.sh`），自动解析 `super` LP 元数据并通过 512B loop 挂载（因 UFS `/dev/sde36` 为 4096B 物理扇区而 FAT32 ESP 为 512B 扇区）：
    ```bash
    sudo /usr/local/sbin/blanc-mount-esp.sh /mnt/esp
    # 更新内核 / initramfs / loader 配置后卸载：
    sudo /usr/local/sbin/blanc-mount-esp.sh --umount /mnt/esp
    ```

---

## 5. 一键编译与导出产物

### 编译命令
```bash
# 编译 EDK2 RELEASE + DEBUG
/home/mahoshojohcg/rzor_fold/edk2/build_blanc_edk2.sh RELEASE DEBUG

# 重新编译 UEFI Linux 7.4 + 外部 initramfs + DTB
/home/mahoshojohcg/rzor_fold/build_blanc_7.4_efi.sh

# 重新打包 esp-blanc.img 与 super-blanc-efi.simg
/home/mahoshojohcg/rzor_fold/edk2/build_super_esp.sh
```

### 导出产物（`/home/mahoshojohcg/rzor_fold/edk2/export/`）

| 文件 | 大小 | SHA-256 | 说明 |
| :--- | :---: | :--- | :--- |
| `boot_edk2_release.img` | 3.01 MiB | `1bb898a84ad754a50c608771d88382a528725cbea7e68c5740c04bcce9dd9297` | 正式版 UEFI（无串口刷屏，直接显示正向 SVG Logo → `systemd-boot`） |
| `boot_edk2_debug.img` | 3.01 MiB | `a81a111fc03e170d704c45d8ccdd841c178a3ddd00d37dfbbdaf6bc4571c54f6` | 调试版 UEFI（带正向 3x 屏幕串口日志与单行 FAULT 摘要） |
| `SILICIUM_UEFI_release.fd` | 3.00 MiB | `2d5284d90db3d72b0c4da002f0611fa6289370a43898109720fb2ea7e42f55a3` | 原始 RELEASE FD |
| `SILICIUM_UEFI_debug.fd` | 3.00 MiB | `0c462cbe41dae4111fbc55e6a41a4a11360e16795e5d1e016cc7511464e55750` | 原始 DEBUG FD |

---

## 6. 刷入与回滚

Motorola ABL 禁用了 `fastboot boot`，需刷入 `boot_a` 验证（不触碰 `boot_b`、`userdata`、`metadata`）：

```bash
# 刷入正式版 EDK2 到 boot_a（推荐日常使用）
fastboot flash boot_a /home/mahoshojohcg/rzor_fold/edk2/export/boot_edk2_release.img
fastboot set_active a
fastboot reboot

# 如需回滚到主线 Linux 7.4 直启镜像（无需 EDK2）：
fastboot flash boot_a /home/mahoshojohcg/rzor_fold/out/boot-blanc-7.4.img

# 或切回原厂 Android boot_b：
fastboot set_active b
```
