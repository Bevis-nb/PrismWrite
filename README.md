# 知序 · 学术写作工作台

知序是一个开源的学术写作桌面工作台。它关注的是一种真实的写作体验：作者的文字可能因为长期使用相似的表达套路而显得模板化，检测结果也未必能反映实际写作过程。知序的目标是帮助作者更自然、清晰地表达自己的观点，而不是规避检测器或承诺任何检测结果。

## 桌面端（Qt 6 / C++）

当前产品方向是跨平台桌面软件，原生界面与 API 客户端位于 `desktop/` 和 `qt-core/`。

需要 Qt 6.4+（Widgets、Core、Network）及 CMake 3.21+。Debian/Ubuntu 可运行依赖引导脚本安装 SDK 并构建：

```bash
./scripts/bootstrap-debian.sh
```

也可先安装 `requirements-dev.txt` 中的 CMake/Ninja，再通过系统包管理器安装 Qt 6 开发 SDK：

```bash
python3 -m venv .venv
.venv/bin/python -m pip install -r requirements-dev.txt
# Debian / Ubuntu: sudo apt-get install build-essential qt6-base-dev qt6-base-dev-tools
PATH="$PWD/.venv/bin:$PATH" cmake -S desktop -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
PATH="$PWD/.venv/bin:$PATH" cmake --build build --parallel
ctest --test-dir build --output-on-failure
```

GitHub Actions 已加入 Qt 6 Linux 构建与 API 客户端测试工作流。

生成的可执行文件为 `zhixu-desktop`（Linux 构建目录为 `build/zhixu-desktop`），可直接运行 `./build/zhixu-desktop`。桌面端提供总览、润色编辑器、文档列表、处理记录、模型/API 设置和帮助页面。编辑器可选提供作者本人的写作样本作为语气和句式偏好参考（默认不随请求发送）；目标是减少通用模板感，同时保留观点与研究内容。API 密钥只保留在程序运行内存中，不写入普通设置文件；草稿和历史保存在用户本机配置中。

## AI 服务接入

- OpenAI Chat Completions 兼容协议：设置完整端点、模型、密钥和温度。
- 自定义 HTTP JSON：设置 JSON 请求模板、响应文本路径和额外请求头。模板占位符：`{{model}}`、`{{system}}`、`{{user}}`、`{{temperature}}`；请求头可以使用 `{{apiKey}}`。
- 适用于多数非流式 JSON API。流式、OAuth、多步骤签名等服务需要额外 adapter。
- 请求由桌面应用直接发送至你配置的服务商。请查看服务商的数据处理政策与费用说明。

## 浏览器预览

仓库根目录的 `index.html`、`styles.css` 和 `app.js` 是早期界面原型，可用于快速预览；它不是桌面端的技术目标。启动方式：

```bash
python3 -m http.server 4173 --bind 0.0.0.0
```

浏览器版数据存于当前浏览器的 `localStorage`；直连 API 还受服务商 CORS 限制。没有 API 配置时的演示输出只做少量本地措辞替换，不代表真实模型结果。

## 学术规范

知序用于表达编辑与写作辅助，不负责替代研究、验证事实或核对引用。请保留真实的研究过程与个人贡献，认真核验模型输出，并遵守所在机构的 AI 使用规定。

## 开源许可

MIT License，详见 [`LICENSE`](LICENSE)。
