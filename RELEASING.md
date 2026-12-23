# 发布当天的次序

以 1.1 为例。每一步做完、核过，再做下一步。

1. **作者说“发”。** 前提是作者在 Windows、macOS 上都试过测试包。

2. **改日期，并进 main。** 在 release-1.1 上把日期改成发布当天：CHANGELOG 的“## 1.1（年-月-日）”、CITATION.cff 的 date-released 两处必改；跨了月，改规范“版本：”一行的年月；跨了年，再改 README、README.en 引用里的年份。推上去。改了 CHANGELOG，Linux 安装包、macOS、Windows 三个流程都会跑；等三个都通过，再把 release-1.1 快进并入 main。发布流程会核对这几处日期是否一致、是否与当天相差不超过一天，漏改的发不出去。

3. **运行发布流程。** 1.1 与海峰五笔 10.0.1 一起发，先运行这边的，再运行海峰五笔的。在 GitHub 的 Actions 页面选“发布”，点 Run workflow，分支选 main，版本填 1.1。流程跑完，Release v1.1 上应有 14 个文件：全表、简化版、规范，Windows 安装程序、macOS 安装包，八个 Linux 安装包，加上 SHA256SUMS.txt。

4. **Zenodo。** 不用另外操作：GitHub 上一发布，Zenodo 就自动存一份，存档文件名是 haifengwubi/haifengbihua-v1.1.zip。著录取自仓库里的 `.zenodo.json`；有了这个文件，Zenodo 就不看 CITATION.cff。过半小时左右，核对：
   - <https://doi.org/10.5281/zenodo.25451012> 已指到 1.1 的记录；
   - 记录上写的是 Version 1.1、Dataset、BSD 三条款许可，作者“孙, 海峰”，并有一条 “Is supplement to” 指向 GitHub 的 v1.1。

   一小时还没有，作者登录 Zenodo，到 GitHub 那一页看这个仓库的开关和报错。归档失败不影响 GitHub 上的发布：在 1.0 的记录上点 New version，手工传 GitHub 发布页上的源码 zip，照 `.zenodo.json` 填著录即可。只是著录有错，在记录上点 Edit 改，不用重新归档。

5. **下载点。** okuc.net 每 10 分钟查一次 GitHub 上的新版。核对 <https://okuc.net/haifengbihua/download/latest.json> 的版本已是 1.1，下载目录里 14 个文件齐全。这一步要排在第 6 步前面：主页上的下载按钮指向这里，文件没同步过来，按钮就是坏的。

6. **主页仓库。** 两个主页由 haifengwubi.github.io 仓库 `pages/` 里的一份模板、两份内容生成。两个主页一次更新：等海峰五笔 10.0.1 的下载点也到了新版，在 bihua-home 分支上核对 `pages/haifengbihua.txt`、`pages/haifengwubi.txt` 的 `@@ version` 是 1.1、10.0.1，`@@ date` 都是发布当天，然后运行：

   ```sh
   python3 tools/build_pages.py
   python3 tools/build_pages.py --check
   ```

   第一条生成两个主页，第二条核对，不报错就提交，并进 main。等 10 分钟，让服务器同步过来。以后只发海峰笔画的时候，从 main 另开分支，只改 `pages/haifengbihua.txt`；海峰五笔主页码表一栏写着海峰笔画的版本号，也在那一次改。

7. **服务器。** 作者登录服务器，照抄运行：

   ```sh
   sudo bash /srv/okuc-site/current/tools/okuc-bh-setup.sh
   ```

   这是第 6 步同步过来的那份脚本。最后几行应是两行 200，加一行“下载点上的版本：1.1”。校验不过时，脚本会恢复原来的配置，线上照旧，并打出报错。

8. **核对。**
   - <https://okuc.net/haifengbihua/>：海峰笔画主页，写着 1.1 和发布日期；
   - macOS 的终端命令 `curl -fsSL https://okuc.net/haifengbihua/mac.sh | bash`：在一台 Mac 上运行，装好能打字；
   - <https://okuc.net/haifengwubi/>：码表一栏写着海峰笔画 1.1，链到海峰笔画主页；
   - 海峰五笔主页导航里有“海峰笔画”，海峰笔画主页导航里有“海峰五笔”，都点得通；
   - <https://haifengbihua.com>：转到 <https://okuc.net/haifengbihua/>；
   - <https://okuc.net/haifengwubi/haifengbihua/>：转到 <https://okuc.net/haifengbihua/>；
   - Zenodo：见第 4 步。

# 版本不变，只换 Windows 安装程序

只是 Windows 安装程序有错、码表和别的文件都没有动的时候，不必出新版：

1. `platforms/windows/RESPIN` 写成“版本:打包号”，打包号从 2 起，版本一换自动作废。CHANGELOG 这一版里写明换了什么，连同新的打包号，如 1.1-2。
2. 推上分支，等“Windows”通过。作者说“发”以后，并进 main。
3. 在 Actions 页面选“换 Windows 安装包”，点 Run workflow，分支选 main。它重编、重测，通过了才换掉发布页上的安装程序和 SHA256SUMS.txt，并更新说明；标签和别的文件不动。
4. 下载点每一版只同步一次，换过文件要作者在服务器上运行：

   ```sh
   sudo bash -c "$(sed 's/okuc-dl/okuc-bh/g' /srv/okuc-site/current/tools/okuc-dl-refresh.sh)"
   ```
