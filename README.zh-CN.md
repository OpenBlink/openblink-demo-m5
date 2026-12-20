# OpenBlink Demo M5 (中文)

[![English](https://img.shields.io/badge/language-English-blue.svg)](README.md)
[![中文](https://img.shields.io/badge/language-中文-red.svg)](README.zh-CN.md)
[![日本語](https://img.shields.io/badge/language-日本語-green.svg)](README.ja.md)
[![Ask DeepWiki](https://deepwiki.com/badge.svg)](https://deepwiki.com/OpenBlink/openblink-demo-m5)

## 什么是 OpenBlink

**_OpenBlink_** 是一个从 **_ViXion Blink_** 分支出来的开源项目。

- 可以使用 Ruby 这种高效轻量级语言来开发嵌入式设备。
- 程序重写和调试控制台完全无线。（蓝牙低功耗）
- 重写时间少于 0.1 秒，且不涉及微处理器重启。（我们称之为"Blink"）

## 构建与烧录

通过 `idf.py` 或 ESP-IDF VS Code 扩展使用 ESP-IDF 5.5 或更高版本。CI 使用 ESP-IDF 5.5.7。由于未验证两块板卡的 PlatformIO 干净构建，已移除其配置。

`src/idf_component.yml` 中的开发版 Git 覆盖需要 Component Manager **3.1.3**。ESP-IDF 5.5 默认限定为 2.x，请使用单独安装的 SDK。激活环境后，将 `$IDF_PATH/tools/requirements/requirements.core.txt` 中的 `idf-component-manager~=2.2` 替换为 `idf-component-manager==3.1.3`，然后运行：

```sh
export IDF_PYTHON_CHECK_CONSTRAINTS=no
python -m pip install idf-component-manager==3.1.3
```

使用 `rake` 构建 [mruby 4.1.1 发布归档](https://github.com/mruby/mruby/releases/download/4.1.1/mruby-4.1.1.tar.gz)，将其 `bin` 目录加入 `PATH`，并确认 `mrbc --version` 显示 `RITE0400`。构建时会生成内嵌的 Ruby 字节码。

```sh
git clone https://github.com/OpenBlink/openblink-demo-m5.git
cd openblink-demo-m5
idf.py set-target esp32s3  # M5 StampS3；M5 ATOM 使用 esp32
idf.py build
idf.py -p PORT flash monitor
```

升级或回滚时请勿擦除整片闪存。新下载保存到 NVS 键 `openblink/slot1_v4` 和 `openblink/slot2_v4`。旧键 `openblink/slot2` 只读，仅在新插槽 2 和恢复出厂标记均不存在时读取。遇到 RITE0300、损坏数据或读取错误时，使用出厂程序且保留原数据。`Blink.factory_reset!` 仅清除新键，禁用对旧键的回退，然后重启。`R` 仅重启。NVS 分区不变；15 KiB 是单次传输上限，不代表 NVS 能同时保存两份最大尺寸程序。

请仅使用可信的 **RITE0400** 字节码。开发依赖早于 [CVE-2026-86547 修复](https://www.cve.org/CVERecord?id=CVE-2026-86547)，不要让此固件接收不可信的字节码或连接。Registry 发布仍暂缓。

## 文档

有关更详细的文档，请查看[文档目录](./doc)
如需查阅 AI 驱动的全面文档以帮助您理解代码库，请访问[DeepWiki](https://deepwiki.com/OpenBlink/openblink-demo-m5)

## mruby/c LED 控制 API

OpenBlink 提供了一个简单的 API，通过 mruby/c 控制板载 RGB LED。

### 可用的类和方法

#### LED 类

- `LED.set([r, g, b])` - 设置 RGB LED 颜色。每个值应在 0-255 之间。

### 示例：LED 闪烁代码

这是一个使 LED 以不同颜色闪烁的简单示例：

```ruby
# RGB LED 闪烁示例
while true do
  # 红色
  LED.set([255, 0, 0])
  sleep 1

  # 绿色
  LED.set([0, 255, 0])
  sleep 1

  # 蓝色
  LED.set([0, 0, 255])
  sleep 1

end
```

此示例演示了：

- 使用`LED.set`方法设置 RGB LED 颜色
- 使用数组指定 RGB 值
