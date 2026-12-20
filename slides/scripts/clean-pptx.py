#!/usr/bin/env python3
"""Slidev PPTX 导出后处理：

1. 重压缩（去除 zip 目录项，Slidev 导出产物在部分 PowerPoint 版本会报“需要修复”）；
2. 回填 docProps/core.xml 元数据：dc:creator / cp:lastModifiedBy / dc:subject。
   Slidev 导出时 creator 为空、subject 固定为“PptxGenJS Presentation”，
   在 PowerPoint“文件-信息”面板与资源管理器属性中观感欠佳。

用法: clean-pptx.py FILE.pptx [FILE.pptx ...]
      环境变量 PPTX_AUTHOR 可覆盖默认作者。
"""
from __future__ import annotations

import os
import re
import sys
import zipfile
from pathlib import Path

DEFAULT_AUTHOR = "Professional C++ 学习仓库"
DEFAULT_SUBJECT = "Professional C++ 课程课件（Slidev 导出）"


def _fill_metadata(core_xml: bytes) -> bytes:
    text = core_xml.decode("utf-8")
    author = os.environ.get("PPTX_AUTHOR", DEFAULT_AUTHOR)
    subject = os.environ.get("PPTX_SUBJECT", DEFAULT_SUBJECT)

    def set_tag(xml: str, tag: str, value: str) -> str:
        escaped = value.replace("&", "&amp;").replace("<", "&lt;").replace(">", "&gt;")
        if re.search(rf"<{tag}(?:\s[^>]*)?>", xml):
            # 标签已存在（无论内容是否为空）→ 仅替换其文本内容
            return re.sub(
                rf"(<{tag}(?:\s[^>]*)?>)(.*?)(</{tag}>)",
                lambda m: m.group(1) + escaped + m.group(3),
                xml,
                flags=re.DOTALL,
            )
        # 标签缺失 → 插入到 coreProperties 起始标签之后
        return xml.replace("<cp:coreProperties>", f"<cp:coreProperties><{tag}>{escaped}</{tag}>", 1)

    text = set_tag(text, "dc:creator", author)
    text = set_tag(text, "cp:lastModifiedBy", author)
    text = set_tag(text, "dc:subject", subject)
    return text.encode("utf-8")


def clean(path: Path) -> None:
    tmp = path.with_suffix(path.suffix + ".cleaning")
    with zipfile.ZipFile(path) as zin, zipfile.ZipFile(tmp, "w") as zout:
        for info in zin.infolist():
            if info.filename.endswith("/"):
                continue
            data = zin.read(info.filename)
            if info.filename == "docProps/core.xml":
                data = _fill_metadata(data)
            zout.writestr(info, data, compress_type=info.compress_type)
    tmp.replace(path)


def main() -> int:
    if len(sys.argv) < 2:
        print("usage: clean-pptx.py FILE.pptx [FILE.pptx ...]", file=sys.stderr)
        return 1
    for arg in sys.argv[1:]:
        path = Path(arg)
        if not path.is_file():
            print(f"not a file: {path}", file=sys.stderr)
            return 1
        clean(path)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
