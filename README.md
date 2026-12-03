# ai-3d-photo

`ai-3d-photo` 是一个 Codex 技能，可根据单层正交平面图描绘建筑几何，并在本地渲染一张固定视角的 **1840 × 1250 PNG** 作为 **3D 建筑剖视图**。几何数据可复用，也可用 AI 建议的参数微调成图色彩。

## 效果展示

### 原始平面图 · 三室一厅

![三室一厅原始平面图](./references/三室一厅.png)

### 3D 剖视图 · 三室一厅

![三室一厅的固定视角 3D 剖视图](./references/三室一厅-3D剖视图.png)

这组图片用于展示效果。原始平面图的文件名以 `.png` 结尾，实际编码是 JPEG。若要用它重新渲染，请先导出为 PNG，再按下文的流程描绘几何。

## 安装方法

1. **安装渲染依赖。** 需要 Python 3、支持 C++17 和 OpenMP 的 GCC（`g++`），以及 libpng 开发包。使用 Windows 时，可以在 WSL 的 Ubuntu 环境中安装依赖并运行渲染命令。

   以下命令适用于 Ubuntu、Debian 和 WSL 中的 Ubuntu。

   ```bash
   sudo apt update
   sudo apt install python3 g++ libpng-dev
   ```

2. **安装 Codex 技能。** 将整个 `ai-3d-photo` 文件夹复制到下列位置之一，保留其中的 `SKILL.md`、`scripts/`、`references/` 和 `agents/`。

   | 使用范围 | 安装后的 `SKILL.md` 路径 |
   | --- | --- |
   | 当前项目 | `<项目根目录>/.codex/skills/ai-3d-photo/SKILL.md` |
   | 当前用户 | `~/.codex/skills/ai-3d-photo/SKILL.md` |

   `~` 指运行 Codex 的用户主目录。如果技能未出现在选择列表中，重启 Codex 后再查看。参见 [Codex 技能安装文档](https://learn.chatgpt.com/docs/build-skills#where-codex-loads-local-skills)。

## 使用方法

### 在 Codex 中使用

上传一张清晰的单层平面图 PNG，然后发送下面这条消息。

```text
用 $ai-3d-photo 把我上传的单层平面图渲染成一张 3D 建筑剖视图。请根据原图核对隔墙、门窗和通行路线，输出 cutaway.png。
```

### 在命令行中使用

从技能根目录运行以下命令。将示例中的文件名替换为实际路径。

**描绘几何并渲染。** 先由视觉模型辅助或手动描绘建筑轮廓、墙体、门窗、分区、家具和楼梯，保存为 `geometry.json`。具体字段与示例见 [几何格式说明](./references/geometry.md)。保留核对后的 JSON，后续可直接复用。

```bash
python3 scripts/render_cutaway.py --input plan.png --geometry geometry.json --output cutaway.png
```

**可选调色。** 渲染结果核对后，可让 AI 根据目标色调给出 `grade.json`，其中包含曝光 `exposure`、对比度 `contrast`、饱和度 `saturation` 和色温 `warmth` 四个数值。命令将调色应用到已有剖视图，并另存为 `styled.png`。

```bash
python3 scripts/render_cutaway.py --input cutaway.png --appearance grade.json --output styled.png
```

## 核心规则

- **以原图为准。** 按图上实际绘制的墙体、门窗、分区和家具建模。文字、尺寸标注与彩色分区线作为读图参考。没有隔墙的分区可用地面材质区分，并保持空间连通。
- **在整张图上定位。** 自定义几何用 `0–1000` 的归一化坐标，包含原图留白。`x` 向右、`y` 向下，渲染器还原原图长宽比。
- **固定相机与剖切。** 正交相机从原图右下角朝建筑中心观察，水平方位角 **45°**，俯角 **40°**。切除图面下侧和右侧的外墙，保留其余外墙及窗户、内部隔墙和门位。
- **保持统一的材质与光照。** 默认使用奶油色墙面、浅木色家具和暖黄色照明。可选调色只调整像素色彩，保留已核对的空间结构。
- **交付前对照原图。** 检查隔墙、门窗、家具和通行路线。遇到模糊或缺失的细节时先复核几何。地板和家具高度采用估算值。

完整工作流见 [SKILL.md](./SKILL.md)。
