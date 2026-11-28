# 交接

## 仓库结构

- `docs/article/zhihu-dfa-minimize.md`：唯一文章版本；图 `fig*.svg` 和 `gen_figs.py` 同目录。
  文章用 9 张图；`gen_figs.py` 只生成这 9 张（早先合成数据的 5 张和 `fig14` 已删）。
- `docs/interactive.html`：交互表格，图走 `article/fig*.svg`。
- `docs/HANDOFF.md`：本文件。
- `src/`：所有 harness/生成器；`scripts/`：运行、测量、生成输入、画图。
- `data/`：已提交小输入和原始文本；大表不入库，见 `data/README.md`。
- `patches/hyperscan-32bit.patch`：32 位状态号改动；`build32` 单独构建。
- `.github/workflows/`：`reproduce-inputs.yml`（词典输入校验）、`bench.yml`（实际跑基准）。

## 当前数据/结论

- 文章内所有表和图在 `docs/article/`；GitHub Pages 已开启（`docs/`），交互页：
  https://topling.github.io/dfa-minimize-bench/interactive.html
- 九家：topling、Hyperscan、OpenFST、libfsm、Lucene、brics、foma、MATA、AutomataLib；
  另加 Hyperscan32 实验行。
- 结语已改：foma 是“最不坏”的竞品（耗时、尺寸、匹配、内存×时间均优于 OpenFST，
  OpenFST 只在峰值堆更低）。
- 输入源文本已提交；`scripts/reproduce-inputs.sh` 可重建全部中立表和词表。
  大表（wiki-2m、identifiers、zh-correct、samples）超 GitHub 100 MB 限制，未提交。

## 待办/风险

1. Hyperscan32 2M 最小化+匹配在跑（PID 1328217，`setsid` 脱离会话，带 `LD_PRELOAD`
   测峰值堆，输出 `/tmp/hs32-wiki.out`）。上一次跑到 2h51m 时随旧会话被杀、无输出，
   这次已避开。跑完补 3.1/3.2/3.3/3.4/3.5/3.6、4.1/4.2、5.1/5.2 和交互页的 2M 列；
   当前是 NA。
2. AutomataLib 2M 因 Java 数组上限失败，补不了；libfsm wiki、brics 多格是算法超时，
   也不是内存能补。
3. `bench.yml` CI 已通过（run 46262997291）。OpenFST 之前直调 `bench_openfst` 缺
   `libfst.so.22`，已改用 `build/bin/run_openfst`；每次 bench 现在会打印 `rc=`，
   libfsm 1M 预期 `rc=124`（1200 s 上限）。`reproduce-inputs.yml` 只校验词典输入。
4. 文章内存×时间表按“表内取整后的耗时 × 峰值”计算；topling 词表/标识符与原始日志
   （如 35.571 ms / 7.295 MB）有约 1% 舍入差。若要求严格原始值，需统一取原始 run。
   topling 正则 DFA 全文统一为 856 ms（原始日志第一次 913.021，后一次 856.025）；
   5.1/4.1 的加粗已改为各列真实最小值（foma/OpenFST/DA/LOUDS/VM）。
5. 图 7/8：Lucene 用 `Automaton`、libfsm 用 `fsm` 图计内存，不是匹配时的
   `ByteRunAutomaton`/VM；图注已披露。OpenFST/foma 已按展开稠密表计。
6. 图 6 有 12 项图例，字号 10.5，比其他图小。

## 常用命令

```bash
./build.sh
./scripts/reproduce-inputs.sh
./scripts/run.sh
./scripts/measure-real.sh <name> <table> <words> adfa|hopcroft
python3 docs/article/gen_figs.py # 输出 docs/article/fig*.svg（9 张）
gh workflow run bench.yml -R topling/dfa-minimize-bench
```

Git 当前是单个根提交，改完用 amend + `git push --force-with-lease`；
推后只 fetch 当前分支的 tracking ref。
