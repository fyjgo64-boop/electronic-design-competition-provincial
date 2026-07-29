# MaixCAM2 PPR 管与钢球检测工程

这套工程面向 H 题场景：

- RTX 4060 Laptop 负责数据整理、YOLO11n 训练和 ONNX 导出。
- MaixCAM2 负责实时推理。
- 类别顺序固定为：
  - `0: ppr_pipe`
  - `1: steel_ball`
- 默认部署输入为 `640 x 480`。钢球尺寸较小，不建议第一版使用
  `320 x 240`。

## 0. 目录

```text
ppr_ball_yolo/
├─ configs/
│  └─ dataset.yaml
├─ data/
│  ├─ classes.txt
│  ├─ raw_videos/
│  │  ├─ bright/          # MaixCAM2 明亮环境视频
│  │  └─ dark/            # MaixCAM2 暗光环境视频
│  ├─ labelimg/           # 抽帧结果和 LabelImg 的同名 txt
│  ├─ dataset/            # build_dataset.py 自动生成
│  └─ calibration/        # make_calibration_zip.py 自动生成
├─ deployment/
│  └─ maixcam2/
│     └─ detect_ppr_ball.py
├─ pruning/
│  └─ README.md
├─ scripts/
│  ├─ extract_frames.py
│  ├─ build_dataset.py
│  ├─ validate_dataset.py
│  ├─ train.py
│  ├─ export_onnx.py
│  └─ make_calibration_zip.py
├─ artifacts/             # 导出的 ONNX、转换后的模型等，不提交 Git
├─ requirements-train.txt
└─ .gitignore
```

## 1. 采集视频

相机必须使用比赛时的实际镜头、安装高度、俯角和视野。不要拿手机视频替代
MaixCAM2 视频。建议至少录制：

- 明亮环境 3 段、暗光环境 3 段，每段 1～3 分钟；
- 空槽、静止球、慢速球、快速球；
- 钢球覆盖凹槽左端、中间、右端和两个端点；
- 允许少量手、线缆和场地杂物进入画面，作为困难样本；
- 固定机位后再采集，避免训练集把“相机晃动”当成目标特征。

只有“一段亮光 + 一段暗光”也可以先验证流程，但不能得到可信的泛化评估。
相邻视频帧非常相似，训练集与验证集不能直接随机逐帧打散。本工程按视频的
时间块分组切分，减少相邻帧泄漏。

把视频分别复制到：

```text
data/raw_videos/bright/
data/raw_videos/dark/
```

然后抽帧：

```powershell
python scripts/extract_frames.py --input data/raw_videos --output data/labelimg --fps 5
```

默认每秒抽 5 帧，并用轻量画面差分跳过高度重复帧。快速运动球会产生运动
模糊，因此不要用清晰度阈值把所有模糊帧删除；模糊球正是模型需要学习的
困难样本。

## 2. 使用 LabelImg 标注

建议为 LabelImg 单独创建 Python 3.10 环境：

```powershell
py -3.10 -m venv .venv-label
.\.venv-label\Scripts\Activate.ps1
pip install labelImg==1.8.6 PyQt5==5.15.11
labelImg data/labelimg data/classes.txt
```

LabelImg 已停止活跃维护，但仍能完成本工程所需的 YOLO 框标注。打开后：

1. 左侧格式切换成 `YOLO`，不要保存为 PascalVOC。
2. 打开 `data/labelimg`，保存目录也选这个目录。
3. 开启 Auto Save。
4. 类别只能使用 `ppr_pipe` 和 `steel_ball`，顺序不得改变。

标注规则：

- `ppr_pipe`：框住画面中完整可见的 PPR 槽/管主体，定义要始终一致。不要
  一会儿框内壁、一会儿框整条支架，也不要拆成多个片段。
- `steel_ball`：尽量紧贴球的可见外缘。快速运动形成拖影时，框住主要实体和
  连续拖影，不要把大面积背景一起框入。
- 球被部分遮挡时，只要人眼仍能确定是钢球，就框可见部分。
- 空槽图片只标 `ppr_pipe`；真正没有任何目标的困难负样本需要一个同名的
  0 字节 `.txt` 文件。
- 不确定是不是球的反光点不要硬标为球。标注一致性比盲目增加数量更重要。

YOLO 标签的每一行格式为：

```text
class_id x_center y_center width height
```

后四项都是相对图像宽高归一化到 0～1 的数值。LabelImg 会自动生成这些值。

建议第一轮标 600～1000 张验证方案，稳定后扩到 1500～3000 张。由于
`ppr_pipe` 几乎每帧都有，而钢球很小，应主动保留更多带球、端点、暗光和
快速运动样本，避免类别严重失衡。

## 3. 构建和检查数据集

训练环境建议使用 Python 3.10 或 3.11：

```powershell
py -3.11 -m venv .venv
.\.venv\Scripts\Activate.ps1
python -m pip install --upgrade pip
pip install -r requirements-train.txt
```

标完后构建数据集：

```powershell
python scripts/build_dataset.py --source data/labelimg --output data/dataset
python scripts/validate_dataset.py --dataset data/dataset
```

脚本会：

- 检查每张图片是否有同名标签；
- 检查类别只能为 0 或 1、坐标必须在 0～1；
- 按“来源视频 + 连续时间块”分组切分 train/val/test；
- 复制到 Ultralytics 标准目录。

若脚本报告 `missing label`，先回 LabelImg 补标，不能把未标完的图片自动当
负样本。

## 4. RTX 4060 Laptop 训练

```powershell
python scripts/train.py --device 0 --batch 16 --epochs 160
```

显存不足时将 `--batch 16` 改为 `--batch 8`。输出位于：

```text
runs/ppr_ball_yolo11n/weights/best.pt
```

重点检查：

- `steel_ball` 的 recall，漏检比少量可控误检更影响高速球跟踪；
- val/test 中的暗光、快速运动和槽两端；
- 混淆矩阵中是否把螺钉、笔尖、反光点当成钢球；
- 不只看总 mAP，要分开看两个类别。

## 5. 导出 ONNX

```powershell
python scripts/export_onnx.py `
  --weights runs/ppr_ball_yolo11n/weights/best.pt `
  --output artifacts/onnx
```

工程会按官方推荐导出静态 `640 x 480`、opset 17 的 ONNX。导出后先在电脑
上做一次验证：

```powershell
yolo detect predict model=artifacts/onnx/ppr_ball_yolo11n.onnx `
  source=data/dataset/images/test imgsz=480,640
```

## 6. 生成 INT8 量化图片

```powershell
python scripts/make_calibration_zip.py `
  --source data/labelimg `
  --output data/calibration/ppr_ball_calibration.zip `
  --count 100
```

量化图片不需要标签。脚本会尽量平衡亮光/暗光、带球/不带球样本。正式转换
建议使用 80～100 张，且必须来自 MaixCAM2 的真实部署场景。

## 7. 转换为 MaixCAM2 模型

最稳且最省时间的第一条路径是 Sipeed 官方在线转换器：

1. 上传 `artifacts/onnx/ppr_ball_yolo11n.onnx`。
2. 上传 `data/calibration/ppr_ball_calibration.zip`。
3. 目标设备选择 `MaixCAM2`。
4. YOLO 版本选择 `YOLO11`，任务选择 Detect。
5. 输入尺寸确认是宽 640、高 480。
6. 标签顺序确认是 `ppr_pipe, steel_ball`。
7. 正式模型不要启用 Fast mode。

成功后通常得到：

```text
ppr_ball_yolo11n.mud
ppr_ball_yolo11n_npu.axmodel
ppr_ball_yolo11n_vnpu.axmodel
```

三个文件必须放在 MaixCAM2 的同一目录，例如
`/root/my_models/ppr_ball_yolo11n/`。

如需完全离线转换，使用 Sipeed 的 Pulsar2 6.0 工具链。YOLO11 Detect 在
MaixCAM2 上推荐裁剪的三个输出节点为：

```text
/model.23/Concat_output_0
/model.23/Concat_1_output_0
/model.23/Concat_2_output_0
```

Windows 下运行官方转换平台时，建议把转换工程放到纯 ASCII 短路径，例如
`C:\maix_converter_platform`，以免 Docker 绑定含中文的深层路径失败。

## 8. MaixCAM2 部署

通过 MaixVision 把转换结果与
`deployment/maixcam2/detect_ppr_ball.py` 上传到设备，修改脚本顶部
`MODEL_PATH` 后运行。

脚本默认使用 `dual_buff=False`，让检测结果与当前画面严格对应。官方接口的
`dual_buff=True` 可以提高吞吐量，但输出存在缓冲；高速钢球会表现为框落后
一帧。比赛闭环先保证同步，确认余量后再比较两种设置的实测效果。

模型检测的作用是稳定识别“哪一条是槽”和“哪一个是球”。若最终要做闭环
摆球控制，推荐融合方式是：

```text
YOLO 检测 PPR 管/钢球并恢复丢失目标
        ↓
在管内 ROI 用圆检测或光流做高频亚像素跟踪
        ↓
三点像素-mm 标定 + 速度滤波
        ↓
UART 发送给 STM32
```

单纯使用 PPR 检测框的左右边缘换算毫米会受检测框抖动影响，适合演示和
丢失恢复，不应替代已有三点标定的精确位置结果。

## 9. 关于剪枝

先阅读 `pruning/README.md`。对 MaixCAM2，YOLO11n 的 INT8 模型通常已经
足够快。结构剪枝可能改变 ONNX 图和输出节点，导致 Pulsar2 转换失败；非
结构化剪枝虽然参数变为零，却通常不会给 NPU 带来实际加速。因此本工程把
剪枝作为基线模型完成后的实验项，而不是默认必经步骤。
