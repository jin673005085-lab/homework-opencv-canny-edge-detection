# OpenCV Canny 边缘检测

程序先把原图转为灰度图，再经过 5×5 高斯滤波和 Canny 双阈值检测，得到黑底白线的边缘图。

## 作业结果

| 零件原图 | 黑白 Canny 边缘图 |
| --- | --- |
| <img src="examples/workpiece.jpg" width="300" alt="零件原图，左端是圆弧，中间有一个方孔和两个圆孔"> | <img src="examples/workpiece-canny.png" width="300" alt="黑底白线的 Canny 边缘图"> |
| **模式一 · 延长最外侧上下边缘** | **模式二 · 提取各方向的直线边缘** |
| <img src="examples/workpiece-outer.png" width="300" alt="红色上边和绿色下边沿原斜率延长到图像边框"> | <img src="examples/workpiece-straight.png" width="300" alt="黄色标出零件的直边和方孔四边"> |

## 算法原理

### 两个模式共用 Canny 边缘图

1. 把彩色图转为灰度图，再用 5×5 高斯滤波平滑噪声，减少孤立像素产生的虚假边缘。
2. Canny 用 Sobel 算子计算水平和垂直梯度。梯度幅值越大，表示该处亮度变化越明显。沿梯度方向做非极大值抑制，只保留局部峰值，将宽边缘细化。
3. 梯度强度经过低阈值 `50` 和高阈值 `150` 筛选。高阈值以上的像素作为强边缘，介于两个阈值之间的像素只有能与强边缘连通时才保留。边缘像素为白色（255），其余像素为黑色（0）。

### 模式一 · 选外边界并延长

`cv::HoughLinesP` 根据边缘像素对直线的投票提取候选线段。程序保留和水平夹角不超过 30° 的线段，再找横向有重叠、上下顺序一致且有足够间距的线段对。评分为**横向重叠宽度 × 重叠区两端的较小垂直间距**，更长且相隔更远的一对分数更高。

由每条线段的两个端点求斜率 $k=(y_2-y_1)/(x_2-x_1)$，用 $y=y_1+k(x-x_1)$ 计算图像最左列和最右列处的坐标，再调用 `cv::clipLine` 裁剪。斜率保持不变，因此延长线也可能与图像的上边框或下边框相交。

### 模式二 · 从轮廓中提取直线段

`cv::findContours` 把白色边缘组织成有序轮廓。`cv::approxPolyDP` 用 Douglas–Peucker 算法，以约 1 像素的容差把轮廓简化为折线。相邻顶点形成候选段，程序保留达到最短长度的线段，判断短线段前后是否连续向同一方向小幅转弯，据此滤掉部分圆弧。方向不参与筛选，所以横向、纵向和倾斜的直线都能保留。

## 运行

编译后，在仓库根目录执行。命令使用上面的零件原图，并把结果保存到新的 PNG 文件。

### 模式一 · 延长最外侧上下边缘

这条命令输出红色上边和绿色下边的延长图，以及黑白 Canny 图。如果选不到两条边界，黑白 Canny 图仍会保存。

```powershell
.\build\Release\canny_edges.exe --outer '.\examples\workpiece.jpg' '.\我的延长线.png' '.\我的Canny.png'
```

### 模式二 · 提取各方向的直线边缘

黄色线显示检测到的长边、与其垂直的短边以及方孔四边。最短长度为 10 像素，大图的最短长度随图像短边尺寸增加。非常平缓的弧线可能符合直线近似。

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
