# OpenCV Canny 边缘检测

程序先把原图转为灰度图，再经过 5×5 高斯滤波和 Canny 双阈值检测，得到黑底白线的边缘图。

## 作业结果

| 零件原图 | 黑白 Canny 边缘图 |
| --- | --- |
| <img src="examples/workpiece.jpg" width="300" alt="零件原图，左端是圆弧，中间有一个方孔和两个圆孔"> | <img src="examples/workpiece-canny.png" width="300" alt="黑底白线的 Canny 边缘图"> |
| **模式一 · 延长最外侧上下边缘** | **模式二 · 提取各方向的直线边缘** |
| <img src="examples/workpiece-outer.png" width="300" alt="红色上边和绿色下边沿原斜率延长到图像边框"> | <img src="examples/workpiece-straight.png" width="300" alt="黄色标出零件的直边和方孔四边"> |

## 运行

编译后，在仓库根目录执行。命令使用上面的零件原图，并把结果保存到新的 PNG 文件。

### 模式一 · 延长最外侧上下边缘

用 `cv::HoughLinesP` 找出直线段，按横向重叠范围和垂直间距选择一对外侧边界。把红色上边和绿色下边沿原斜率延长到原图边框，同时另存黑白 Canny 图。候选线与水平的夹角最大为 30°。如果选不到两条边界，黑白 Canny 图仍会保存。

```powershell
.\build\Release\canny_edges.exe --outer '.\examples\workpiece.jpg' '.\我的延长线.png' '.\我的Canny.png'
```

### 模式二 · 提取各方向的直线边缘

用 `cv::findContours` 获取 Canny 轮廓，再用 `cv::approxPolyDP` 拟合直线段。黄色线保留检测到的位置和长度，可标出长边、与其垂直的短边以及方孔四边。直线拟合容许约 1 个像素的误差，线段至少长 10 像素，大图的最短长度随图像尺寸增加。非常平缓的弧线可能符合这一近似。

```powershell
.\build\Release\canny_edges.exe --straight '.\examples\workpiece.jpg' '.\我的直线边缘.png'
```

## 用 CMake 编译和测试

需要 CMake 3.16+、支持 C++17 的编译器和 OpenCV 4（`core`、`imgproc`、`imgcodecs`）。下面以 Windows、Visual Studio 2022 x64 为例，在仓库根目录执行，并把 `OpenCV_DIR` 改成包含 `OpenCVConfig.cmake` 的目录。

```powershell
cmake -S . -B build -G 'Visual Studio 17 2022' -A x64 '-DOpenCV_DIR=C:/path/to/opencv/build'
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
```

如果使用 OpenCV 的动态库，把包含相应 DLL 的目录加入 `PATH`。如果使用同级「图像旋转」项目中已有的 `opencv-install` 静态库，配置时将 `-DOpenCV_DIR=...` 换成 `-DOpenCV_STATIC=ON` 即可。

可以在 `main.cpp` 的 `cannyEdges` 函数中调整 Canny 的低、高阈值，默认为 `50` 和 `150`。模式一适用于上下边缘较直、对比明显的单个目标，复杂背景中的长直线可能影响选线。
