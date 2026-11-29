# OpenCV Canny 上下边缘检测

程序先将原图转成灰度图，经 5×5 高斯滤波后调用 `cv::Canny`，生成黑白边缘图。再用 `cv::HoughLinesP` 找直线段，从与水平方向夹角不超过 30° 的候选线中选出有共同横向范围、彼此分开的上下边界。候选线之间的横向重叠越宽、垂直间距越大，得分越高。

红线标记上边缘，绿线标记下边缘。每条线沿检测到的斜率向两端延长，并由 `cv::clipLine` 裁剪到原图边框。斜线可以与上、下边框相交。

![红色上边缘和绿色下边缘延长到图像边框](示例-标注.png)

## 运行

编译后，在仓库根目录执行。

```powershell
.\build\Release\canny_edges.exe '.\示例.png' '.\我的结果.png' '.\我的Canny.png'
```

把 `示例.png` 换成自己的图片路径。最后一个参数可省略。程序仅创建新的 `.png` 输出文件。无法找到两条边界时，程序会报告错误，并保留已请求生成的黑白边缘图。

## 用 CMake 编译和测试

需要 CMake 3.16+、支持 C++17 的编译器和 OpenCV 4（`core`、`imgproc`、`imgcodecs`）。下面以 Windows、Visual Studio 2022 x64 为例，在仓库根目录执行，并把 `OpenCV_DIR` 改成包含 `OpenCVConfig.cmake` 的目录。

```powershell
cmake -S . -B build -G 'Visual Studio 17 2022' -A x64 '-DOpenCV_DIR=C:/path/to/opencv/build'
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
```

如果使用 OpenCV 的动态库，把包含相应 DLL 的目录加入 `PATH`。如果使用同级「图像旋转」项目中已有的 `opencv-install` 静态库，配置时将 `-DOpenCV_DIR=...` 换成 `-DOpenCV_STATIC=ON` 即可。

适合上下边缘较直、对比度明显的单个目标，比如板材或纸张。复杂背景里的长直线可能被选中。`main.cpp` 的 `cannyEdges` 中可以调整 Canny 的低、高阈值（默认 `50` 和 `150`）。
