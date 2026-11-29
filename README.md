# ESP32-S3 USB 摄像头网页图传（sketch4）

用 ESP32-S3 直接驱动 USB 摄像头（UVC），把实时画面通过 WiFi 推到网页上。摄像头走 USB Host，
画面为 MJPEG 流，浏览器原生播放，无需安装任何 App 或插件。

- 分辨率：640 × 480（可在 `sketch4.ino` 里改，见「进阶」）
- 帧率：约 14–15 fps
- 访问方式：浏览器打开 `http://<ESP32的IP>/`

![网页界面](UI.png)

---

## 一、硬件连接

![实物连接与出图效果](demo.jpg)

> **结构很简单，两步搞定：**
> 1. 用 **Type-C** 把摄像头接到开发板上带 `USB` 丝印的口；
> 2. **短接板子背面的 USB-OTG 焊点**（不短接就不出图）。

### 1.1 摄像头要求

- 必须是 **USB Full Speed（全速）** 设备，且支持 **MJPEG** 输出；USB 2.0 High Speed 的摄像头不行。
- 本工程实测可用：淘宝「小智 USB 摄像头」（内含麦克风/扬声器，但本工程只用了视频）。
- 开发板：ESP32-S3（PSRAM 建议 8MB，OPI 模式；本工程用 N16R8）。

### 1.2 接线方式

有两种接法，任选其一：

**方式 A：Type-C 转 USB（推荐，不剪线）**

用 Type-C 转 USB-A 线，把摄像头接到开发板上**带 `USB` 丝印的 Type-C 母座**，
**不要接到标注 `COM` 的那个口**（COM 口是 USB 转串口，用于烧录和日志）。

**方式 B：剪线直连（博客原方案）**

把 USB 线剪开，按下面接杜邦线到开发板引脚：

| USB 摄像头线 | 颜色 | ESP32-S3 引脚 |
| --- | --- | --- |
| VBUS / 5V | 红 | 5V |
| GND | 黑 | GND |
| D+ | 绿 | **GPIO20** |
| D− | 白 | **GPIO19** |

> 引自 [CSDN 博客「基于ESP32-S3的USB摄像头开发」](https://blog.csdn.net/jumsy_l/article/details/163247952)：
> “USB 摄像头 红线接 5V；黑线接 GND；D+ (绿线) 接 GPIO20；D− (白线) 接 GPIO19。”

### 1.3 关键注意事项

1. **短接 USB-OTG 焊点**：部分开发板背面有 `USB-OTG` 焊点需要短接，否则芯片无法启用 USB 数据传输功能。
2. **GPIO19 / GPIO20 被占用**：启用 USB Host 后这两个脚专用于 D−/D+，不能再做其他用途。
3. **烧录和日志走 UART0**：因为 GPIO19/20 被 USB 占用，USB CDC 不能用，烧录/串口日志必须走 UART0（TX=GPIO43、RX=GPIO44）对应的那个 `COM` 口。
4. **全速设备上拉在 D+（GPIO20）**：如果你用万用表量到 D+ 约 3.3V、D− 接近 0V，说明摄像头已正确识别为全速设备，接线没问题。

---

## 二、WiFi 配置（推荐：手机热点方案）

最省事、最稳定的方式是：**手机开热点，电脑和 ESP32 都连这个热点**，这样三者在同一局域网，浏览器能直接访问 ESP32。

### 2.1 手机开热点

1. 手机开启个人热点（**务必选 2.4GHz**，ESP32-S3 不支持 5GHz）。
2. 记下热点名称和密码，例如名称 `MyPhone`、密码 `12345678`。
3. 让电脑连上这个热点（Windows：任务栏 WiFi 图标 → 选热点名称 → 输密码）。

### 2.2 修改固件里的 WiFi 账号

打开 `sketch4.ino`，找到顶部这几行，改成你的手机热点信息：

```cpp
static const char *WIFI_SSID = "MyPhone";    // 手机热点名称
static const char *WIFI_PASS = "12345678";   // 手机热点密码
```

> 默认是 `shy` / `12345678`，请按实际情况修改后重新编译烧录。

### 2.3 AP 回退机制（连不上热点时）

如果 ESP32 连不上指定 WiFi（比如热点没开、密码错、路由器暂时扫不到），
固件会在约 12 秒后**自动回退为热点模式**：

- 热点名称：`ESP32S3-UVC`
- 密码：`12345678`
- 地址：`http://192.168.4.1/`

此时改用手机或电脑连接 `ESP32S3-UVC` 这个热点，再访问 `192.168.4.1` 即可。
串口日志里会打印 `[WiFi] mode=AP ip=192.168.4.1` 和 `NO_AP_FOUND` 之类的提示。

---

## 三、编译与烧录

### 3.1 环境要求

- Arduino IDE 2.x + ESP32 开发板包 **3.3.11**（其他版本可能因 USB Host 库 API 变化而不兼容）。
- 本工程把 `usb_stream` 驱动源码 vendor 到了 `src/` 下，并通过 `usb_stream_config.h` 注入 Kconfig 宏，
  **不需要额外安装任何第三方库**。

### 3.2 用 Arduino IDE 图形界面

1. 用 Arduino IDE 打开本目录下的 `sketch4.ino`。
2. 菜单「工具 → 开发板 → ESP32 Arduino → ESP32S3 Dev Module」。
3. 按下面配置（与命令行脚本一致）：

   | 选项 | 值 |
   | --- | --- |
   | USB CDC On Boot | Disabled |
   | PSRAM | OPI |
   | Flash Size | 16MB |
   | Partition Scheme | Huge APP (3MB No OTA/1MB SPIFFS) |
   | CPU Frequency | 240MHz |
   | Flash Mode | QIO |
   | Upload Speed | 921600 |
   | Debug Level | Debug |

4. **关键**：在 Arduino IDE 里还得让编译器带上 `-include usb_stream_config.h`。
   图形界面不便设置时，直接用下面的命令行脚本更省事。

### 3.3 用命令行（推荐）

工程上一级目录提供了 `build_sketch4.sh`，已把所有参数（含 `-include`）写死，一键编译：

```bash
bash ../build_sketch4.sh
```

编译成功后，用 Arduino CLI 烧录（把 `COM6` 换成你的实际串口，可在设备管理器里查）：

```bash
"D:/software/Arduino IDE/resources/app/lib/backend/resources/arduino-cli.exe" \
  --config-file "C:/Users/Administrator/.arduinoIDE/arduino-cli.yaml" \
  upload \
  --fqbn "esp32:esp32:esp32s3:USBMode=default,CDCOnBoot=default,PSRAM=opi,FlashSize=16M,PartitionScheme=huge_app,CPUFreq=240,FlashMode=qio,DebugLevel=debug" \
  --port COM6 \
  --input-dir ../build4dbg \
  .
```

> 路径按本机环境写的，换机器时改成自己的 Arduino CLI 路径和配置路径。
> 烧录时如果提示端口占用，先关掉 Arduino IDE 的串口监视器。

### 3.4 确认烧录成功

打开串口监视器（波特率 115200），应看到类似：

```
[WiFi] connecting to MyPhone...
[WiFi] mode=STA ip=192.168.159.161
[UVC] connect_wait=0x0
[HTTP] ready at http://192.168.159.161/
[UVC] 640x480 fps=14 total=84
```

看到 `[UVC] 640x480 fps=...` 就说明摄像头已正常出图。

---

## 四、怎么用

1. 确保电脑和 ESP32 连的是**同一个 WiFi**（手机热点）。
2. 浏览器打开串口日志里显示的 IP，例如 `http://192.168.159.161/`。
3. 页面上：
   - **开始实时流 / 停止实时流**：播放 MJPEG 实时画面。
   - **拍一张快照**：抓取当前一帧静态图。
   - **下载画面**：把当前画面保存为 JPG。
   - **画质增强：开/关**：切换对比度/饱和度滤镜，方便和原图对比。
   - **全屏**：全屏观看。
   - 右侧卡片实时显示分辨率、帧率、累计帧数、网络模式、IP、运行时间。

界面截图见本文开头的 `UI.png`。

### HTTP 接口（进阶）

| 路径 | 说明 |
| --- | --- |
| `/` | 监控主页 |
| `/stream` | multipart MJPEG 视频流 |
| `/capture` | 单帧 JPEG |
| `/status` | JSON 状态（connected / w / h / fps / frames / ip / mode / uptime） |

---

## 五、常见问题

**Q：网页打不开 / 访问超时？**
先看串口日志确认 ESP32 拿到的 IP。若日志显示 `mode=AP ip=192.168.4.1`，说明它连不上你配置的 WiFi，
请连 `ESP32S3-UVC` 热点后访问 `192.168.4.1`。若显示 `NO_AP_FOUND`，检查热点是否开启、是否 2.4GHz、
密码是否正确。

**Q：能看到页面但画面糊？**
这颗摄像头的 MJPEG 压缩质量有限。已针对清晰度做过优化：切到 640×480 档（同样码率下每像素数据更多，
比 1280×720 更锐利）并加了网页画质增强滤镜。若仍不理想，尽量避免正对强光源（过曝会丢细节），
或检查镜头是否需要物理调焦。

**Q：串口一直刷 `fps=0` 或看不到 `[UVC] xxx fps`？**
检查接线（尤其 D+/D− 是否对应 GPIO20/GPIO19）、USB-OTG 焊点是否短接、摄像头是否为全速 MJPEG 设备。

**Q：想改回 1280×720 或其他分辨率？**
编辑 `sketch4.ino` 里：

```cpp
cfg.frame_width  = 640;
cfg.frame_height = 480;
```

摄像头支持的档位可从串口启动日志的 `VS MJPEG Frame Descriptor` 里看到（本实测摄像头为
1280×720 / 800×480 / 640×480 / 480×320 四档）。改完重新编译烧录即可。

---

## 六、文件说明

| 文件 | 用途 |
| --- | --- |
| `sketch4.ino` | 主程序：UVC 采集、WiFi、HTTP 服务 |
| `web_page.h` | 网页 HTML/CSS/JS（以 C 字符串内嵌，无需文件系统） |
| `usb_stream_config.h` | 注入驱动需要的 Kconfig 宏 |
| `src/`、`*.h` | vendor 进来的 `usb_stream` 驱动源码与头文件 |
| `UI.png` | 网页界面截图 |
| `demo.jpg` | 实物接线与出图效果照片 |
| `web_preview.html` | 网页静态预览（仅供本地看样式，无后端功能） |
| `../build_sketch4.sh` | 一键编译脚本 |

参考：[CSDN 博客：基于ESP32-S3的USB摄像头开发](https://blog.csdn.net/jumsy_l/article/details/163247952)
