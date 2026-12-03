---
name: ai-3d-photo
description: Turn zoned office floor-plan PNGs into deterministic fixed-angle 3D cutaways and apply optional AI-guided color grading. Use for the reference plans or for a new orthogonal plan with traced geometry.
---

# ai-3d-photo

使用上传的PNG文件作为真实依据。该技能包含户型图.png和成都分公司.png的校准模型。对于其他楼层平面图，请在渲染前检查图纸并追踪其几何形状。

## Output

渲染一张1840 × 1250的PNG。使用正交相机从原始右下角朝建筑物中心观察，水平方位角为45°，俯角为40°。为可见性，切掉下方和右侧的外墙。保留其他外墙及其窗户、内部隔墙和门的位置，以及办公室分区。保持奶油色墙壁、浅色木质家具和暖黄色照明。

## Workflow

1. 对于已知的计划，运行`python3 scripts/render_cutaway.py --input PLAN.png --output CUTAWAY.png`。支持重命名和像素完全相同的副本。
2. 若需使用不同的平面图，请使用视觉模型或按照[几何参考](references/geometry.md)中的描述手动追踪足迹、薄墙条、开口、区域、家具和楼梯。使用`python3 scripts/render_cutaway.py --input PLAN.png --geometry GEOMETRY.json --output CUTAWAY.png`进行渲染。保留已接受的几何JSON文件，以便重复渲染该平面图。该脚本从本地渲染器获取相机、世界比例和切割面。
3. 根据平面图检查保存的PNG文件。核实分区、门、窗、家具和人流路线。如果识别不完整，在最终确认之前先纠正痕迹。将模糊不清的图纸视为需要复审。地板和家具的高度是估算的。
4. 对于保持结构的AI增强，将已接受的PNG文件和可选样式提供给模型，并从几何参考中请求四个数字等级参数。使用`python3 scripts/render_cutaway.py --input CUTAWAY.png --appearance GRADE.json --output STYLED.png`来应用这些参数。保留CUTAWAY.png以供对比。

Runtime needs Python 3 and GCC with C++17, OpenMP, and libpng development headers. A full local render takes about a minute on the development host.
