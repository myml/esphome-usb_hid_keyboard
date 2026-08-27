# ESPHome USB HID Keyboard (esp32-s3)

ESP32-S3 通过 TinyUSB 模拟 USB HID 键盘的外部组件（external component）。
esp-idf 框架下无需任何手工配置：`espressif/esp_tinyusb` 依赖和 TinyUSB
sdkconfig 选项都由组件内部声明，`.h` / `.cpp` 会自动参与编译。

## 目录结构

```
components/
└── usb_hid_keyboard/
    ├── __init__.py            # 组件声明：esp_tinyusb 依赖、sdkconfig、源码挂载
    ├── usb_hid_keyboard.h     # 公共 API（usb_hid::keyboard 命名空间）
    └── usb_hid_keyboard.cpp   # TinyUSB HID 驱动实现
example/
└── usb_hid_keyboard.yaml      # 最小示例
```

## 快速开始（git 引用）

把本仓库推到 GitHub（或任意 git 服务器）后，在别人的 ESPHome 配置里加一段：

```yaml
external_components:
  - source:
      type: git
      url: https://github.com/<你的用户名>/<仓库名>
      ref: main

# 激活组件，无需参数
usb_hid_keyboard:

esphome:
  name: my-usb-kbd
  on_boot:
    priority: 1000
    then:
      - lambda: |-
          usb_hid::keyboard::setup();

esp32:
  board: esp32-s3-devkitc-1
  framework:
    type: esp-idf
```

调用方拿到设备挂载后调用键入接口（例如在 `text` 实体或任意 automation 里）：

```yaml
text:
  - platform: template
    name: "USB Keyboard Input"
    id: usb_keyboard_input
    mode: TEXT
    optimistic: false
    max_length: 64
    set_action:
      - lambda: |-
          usb_hid::keyboard::type_text(x.c_str());
```

> 注意：ESPHome 通过 `esphome.h` 自动 include 所有已加载组件的头文件，
> 所以 YAML lambda 里可以直接调用 `usb_hid::keyboard::type_text()`，
> 不需要再写 `esphome: includes:`。
> 但 `type_text()` 前必须先 `setup()` 一次（上电时用 on_boot 调用即可）。

## 组件内部做了什么

`components/usb_hid_keyboard/__init__.py` 的 `to_code()` 等价于原来写在
设备 YAML 里的三样东西，现在引用者无需再写：

```yaml
esp32:
  framework:
    type: esp-idf
    components:
      - name: espressif/esp_tinyusb
        ref: 2.1.1          # 可在 YAML 里通过 tinyusb_version: 覆盖
    sdkconfig_options:
      CONFIG_TINYUSB_ENABLED: "y"
      CONFIG_TINYUSB_HID_COUNT: 1   # int，不能带引号，否则 Kconfig 解析失败回退为 0
```

## 本地开发

开发时不必每次推 git，用 `type: local` 指向仓库里的 `components/` 目录：

```yaml
external_components:
  - source:
      type: local
      path: components   # 相对于配置文件所在目录

usb_hid_keyboard:
  tinyusb_version: 2.1.1   # 可选，默认 2.1.1
```

## 发布成独立仓库（推荐，方便别人引用）

当前 `components/` 目录是自包含的，可以直接独立成仓：

```bash
# 方案一：直接发布当前整个仓库（引用时会拉取整个项目，也能用）
git push origin main

# 方案二：把 components/ 拷到新仓库，只发布组件本体
mkdir usb-hid-keyboard-component && cd usb-hid-keyboard-component
cp -r ../s3key/components .
# 加上 README.md、example/、LICENSE 后
git init && git add . && git commit -m "Extract USB HID keyboard component"
git remote add origin <你的仓库地址>
git push -u origin main
```

两种方式别人都可通过 `external_components` + `type: git` 引用。

## 公共 API

| 函数 | 说明 |
| --- | --- |
| `usb_hid::keyboard::setup()` | 安装 TinyUSB 驱动（幂等，上电调用一次） |
| `usb_hid::keyboard::type_text(const char*)` | 把 ASCII 文本作为键盘按键输出，支持大小写、数字、常用符号 |

## 平台要求

- ESP32 系列（代码在 ESP32-S3 上开发），ESP-IDF 框架
- ESPHome 版本需支持外部组件（2021.12+，建议用最新版）