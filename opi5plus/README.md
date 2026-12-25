# Orange Pi 5 Plus Board Support (OpenHarmony 7.0.2 / Linux 6.6.101)

本目录为 Orange Pi 5 Plus（RK3588，4 GB / 32 GB eMMC）在 OpenHarmony 7.0.2（API 26，Linux 6.6.101）下的板级适配代码，直接对接官方 `device/soc/rockchip/rk3588`，不包含第三方 SoC 覆盖仓。

主要板级内容：

- Linux 6.6 设备树（`rk3588-orangepi-5-plus.dts`、5.5 寸 WKS55FHD001 MIPI DSI、Goodix GT911 横屏触摸映射、OV13855 + DW9714、ES8388 `headset_gpio` 与统一 ESMART0~3 VOP2 图层配置）。
- 内核补丁 `0001`~`0005`（含 OpenHarmony 7.0.2 所需的 `CONFIG_BINDER_ONEWAY_TF_SENDER_INFO=y` 异步 Binder `sender_pid` 补丁）。
- RTL8125B 双 2.5G 网卡微码与大核中断/EEE/BBR 调优工具 `opi5p_net_tune`、RTL8852BE Wi-Fi 6 固件与监管库、Realtek USB 蓝牙 `libbt_vendor`。
- 旋转适配后的 U-Boot / 内核开机 Logo（`logo.bmp`、`logo_kernel.bmp`）。
