# 来源与致谢

这份清单写明《全汉字笔画码表》编制时依据了什么、用过谁的数据、各是什么许可，以及它们有没有进入码表。

**码表里除了开头的说明行，只有码位、字和数字码。** 下面各项数据的文件都没有收进码表，拆分式、笔画中线、轮廓、字形图一概不含。除作者自己 2005 年的码表以外，没有取用别的笔画码表。

## 依据的规范和资料

| 名称 | 用途 |
| --- | --- |
| 《通用规范汉字表》（2013 年） | 确定通用规范汉字的范围 |
| GF 0023—2020《通用规范汉字笔顺规范》 | 通用规范汉字 8,105 字的笔顺和逐笔字形 |
| 《GB 13000.1 字符集汉字笔顺规范》（GF 3002—1999） | 基本区其余各字的笔顺 |
| 《GB 13000.1 字符集汉字折笔规范》（GF 2001—2001） | 笔形的归类 |
| Unicode 18.0 字形图 | 认定字形和交叉。码表里没有图，也没有字形数据 |
| Unihan 数据库（Unicode 18.0） | 取各字的地区来源，定取图的先后；总笔画数作旁证。许可：Unicode License v3 |
| GB 18030—2022《信息技术 中文编码字符集》的字形图 | 核对个别疑难字的字形 |
| 台湾教育部《異體字字典》、《汉语大字典》 | 核对个别疑难字的笔数 |

## 编制中用过的公开数据

| 数据 | 版本或提交 | 许可 | 用途 |
| --- | --- | --- | --- |
| [BabelStone IDS](https://babelstone.co.uk/CJK/IDS.TXT)（Andrew West） | Unicode 16.0 版，文件日期 2025-06-27，取自 yindian/hzbishun 仓库里的副本 | 编者声明拆分式是事实，可以自由使用，不必署名 | 按部件拼合 |
| [yi-bai/ids](https://github.com/yi-bai/ids)（Yi Bai） | 2f5edf5 | MIT | 按部件拼合；总笔画数 |
| [CHISE IDS](https://github.com/chise/ids)（守岡知彦等） | 705448f | GPL-2.0-or-later | 按部件拼合 |
| [animCJK](https://github.com/parsimonhi/animCJK) | 5bcfade | 图形文件为 Arphic Public License，其余为 LGPL | 逐笔中线，用于交叉的几何判定 |
| [Make Me a Hanzi](https://github.com/skishore/makemeahanzi) | bddc96d | graphics.txt 为 Arphic Public License | 逐笔中线和轮廓，用于交叉的几何判定和复核 |
| [yindian/hzbishun](https://github.com/yindian/hzbishun) | 77dbf12 | 仓库未写许可；内容是国家语委规范的电子本 | GB 13000.1 笔顺规范的电子本 |
| [通用规范汉字表字表](https://github.com/shengdoushi/common-standard-chinese-characters-table) | d9b599a | 仓库未写许可；内容是《通用规范汉字表》的字表 | 一、二、三级字的字表 |
| [遍黑体 Plangothic](https://github.com/Fitzgerald-Porthmouth-Koenigsegg/Plangothic_Project) | c626b4b | SIL OFL 1.1 | 核对个别字形时渲染用 |

animCJK 和 Make Me a Hanzi 的图形数据出自文鼎科技以 Arphic Public License 公开的字体。

另有两份数据只用来测量取码指标，没有进码表：Jun Da 的现代汉语字频表（取自 npm 包 hanzi 4.1.2 所附的副本），《通用规范汉字表》的分级字表（即上表的 shengdoushi 仓库）。

## 作者的旧表

作者 2005 年的笔画源码表带交叉码，是作者自己编的，这次用作互校时的对照底本。

北大中文论坛的五类笔画码表由孙海峰、徐孟罗、唐捺之、谢振斌整理；当年参与整理五笔和笔画码表的，还有《五笔爱好者》论坛的网友和深圳大学的同学。

## 编制中的参与者

两个大语言模型参与了编制：Claude（Anthropic）负责流水线、交叉的几何判定、校验和规范的起草；ChatGPT（OpenAI）负责对着规范和字形图独立编码、核对各地区字形、复核分歧。编码规则由作者设计，疑难字的裁定和定稿由作者作出。

## 致谢

- 徐孟罗、唐捺之、谢振斌三位，以及当年参与整理码表的《五笔爱好者》论坛网友和深圳大学的同学。
- rime-stroke 和 ibus-table-chinese 两个项目，多年收录作者的码表并署名。
- 上列各项公开数据的作者，和文鼎科技。
