# QuadRobot 接入说明

测试地图：`/Game/Levels/Testing_QuadRobot`。打开后 Play，沿用第一版 Controller 与输入映射。

| 用途 | 资产 |
|---|---|
| 网格 | `/Game/ArtRes/Meshes/QuadRobot/SKM_QuadRobot` |
| 骨架 | `/Game/ArtRes/Meshes/QuadRobot/SKM_QuadRobot_Skeleton` |
| 物理资产 | `/Game/ArtRes/Meshes/QuadRobot/PHYS_QuadRobot` |
| 角色 | `/Game/Blueprints/Quadguy/BP_QuadGuy` |
| 动画蓝图 | `/Game/QuadConfig/Animes/ABP_QuadRobot` |
| Control Rig | `/Game/QuadConfig/ControlRig/CtrlRig_QuadRobot` |
| GameMode | `/Game/QuadConfig/QuadRobotGameMode` |

`BP_QuadGuy` 是主角色蓝图，现已使用新网格和 `ABP_QuadRobot`，并挂载软跟随相机和选腿红框组件。网格组件保留 `SKM_QG_WhiteBox` 这个名字，因为已有蓝图节点引用它。`BP_QuadRobot` 保留为兼容已有场景引用的子蓝图，并继承这些组件。

Socket 为 Hip0–3、Knee0–3、Foot0–3，索引对应 0=lu、1=ld、2=rd、3=ru。全部挂在同名语义骨骼原点。Foot3 移除了旧白盒专用的 170° 旋转补偿，防止新脚掌翻转。

Rig 保留原 FootTargets / GoIK 接口及四组 Two Bone IK。骨骼初始变换来自新 Skeleton；Pole 控制点按新膝盖弯曲方向配置；关闭 SecondaryAxisWeight 以保留机械骨骼轴向；开启子骨骼传播，使脚尖末端跟随。

导出采用厘米单位、单位骨骼缩放、X 主骨轴，不添加叶骨、不导出动画。Blender 源文件保留 root 与额外末端骨，因此使用独立 Skeleton，不能仅凭骨名相同就假定可无损替换第一版 Skeleton。

验证：重新加载后蓝图/ABP/Rig 引用正确；12 个 Socket 存在；四腿初始 IK 误差为 0，目标向内移动 5% 后误差小于 0.000001 cm；编辑器模拟中角色成功初始化四腿并显示新模型。未验证实体手柄完整操控、复杂曲面攀爬或布娃娃物理；物理资产为自动生成，需要按实际碰撞需求调校。

第一版磁盘资产未覆盖。本次未执行 Git commit/push。切换前场景的另存备份未生成；现有最新自动保存为 `Saved/Autosaves/Game/Levels/Testing_Hall_Auto1.umap`（2026-11-20 00:09），已额外复制到 `_tmp/Testing_Hall_Auto1_preserved.umap`。它不保证包含切换前最后的未保存改动。
