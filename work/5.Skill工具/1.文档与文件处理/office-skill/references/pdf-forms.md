> **PDF 表单专题参考**
> 来源：[anthropics/skills](https://github.com/anthropics/skills)（Apache-2.0），本文件为中文译本，命令、代码与 JSON 结构原文未改动；原文中的 `scripts/` 指本技能的 `scripts/pdf/`。

**关键纪律：必须按顺序完成以下步骤。不许跳步直接写代码。**

要填写 PDF 表单，先检查 PDF 是否有可填写的表单字段。在本文件所在目录运行：
`python scripts/check_fillable_fields.py <file.pdf>`，根据结果进入「可填字段」或「不可填字段」章节，按各自指引操作。

# 可填字段（Fillable fields）

如果 PDF 有可填写的表单字段：

- 在本文件所在目录运行 `python scripts/extract_form_field_info.py <input.pdf> <field_info.json>`。它会生成一个 JSON 文件，字段列表格式如下：
```
[
  {
    "field_id": (字段的唯一 ID),
    "page": (页码，从 1 计),
    "rect": ([left, bottom, right, top] PDF 坐标系下的包围盒，y=0 在页面底部),
    "type": ("text" / "checkbox" / "radio_group" / "choice"),
  },
  // 复选框有 "checked_value" 和 "unchecked_value" 属性：
  {
    "field_id": (字段的唯一 ID),
    "page": (页码，从 1 计),
    "type": "checkbox",
    "checked_value": (把字段设为该值即勾选),
    "unchecked_value": (把字段设为该值即取消勾选),
  },
  // 单选组有 "radio_options" 列表列出可选项。
  {
    "field_id": (字段的唯一 ID),
    "page": (页码，从 1 计),
    "type": "radio_group",
    "radio_options": [
      {
        "value": (把字段设为该值即选中此选项),
        "rect": (此选项单选按钮的包围盒)
      },
      // 其他单选选项
    ]
  },
  // 多选字段有 "choice_options" 列表：
  {
    "field_id": (字段的唯一 ID),
    "page": (页码，从 1 计),
    "type": "choice",
    "choice_options": [
      {
        "value": (把字段设为该值即选中此选项),
        "text": (选项显示文本)
      },
      // 其他选项
    ],
  }
]
```
- 用下面脚本把 PDF 转成 PNG（每页一张图），同样在本文件所在目录运行：
`python scripts/convert_pdf_to_images.py <file.pdf> <output_directory>`
然后分析图片，判断每个表单字段的用途（注意把 PDF 坐标的包围盒换算成图片坐标）。
- 按如下格式创建 `field_values.json`，写入每个字段要填入的值：
```
[
  {
    "field_id": "last_name", // 必须与 extract_form_field_info.py 输出的 field_id 一致
    "description": "用户的姓",
    "page": 1, // 必须与 field_info.json 中的 "page" 一致
    "value": "Simpson"
  },
  {
    "field_id": "Checkbox12",
    "description": "用户年满 18 岁时勾选的复选框",
    "page": 1,
    "value": "/On" // 复选框用它的 "checked_value" 勾选；单选组用 "radio_options" 里某个选项的 "value"
  },
  // 更多字段
]
```
- 在本文件所在目录运行 `fill_fillable_fields.py` 生成已填写的 PDF：
`python scripts/fill_fillable_fields.py <input pdf> <field_values.json> <output pdf>`
脚本会校验你提供的字段 ID 与值是否有效；打印报错就修正对应字段后重试。

# 不可填字段（Non-fillable fields）

如果 PDF 没有可填写的表单字段，就添加文本注释（annotation）。先尝试从 PDF 结构提取坐标（更精确），必要时再退回目视估计。

## 第一步：优先尝试结构提取

运行下面脚本，提取文本标签、横线与复选框及其精确 PDF 坐标：
`python scripts/extract_form_structure.py <input.pdf> form_structure.json`

生成的 JSON 包含：
- **labels**：每个文本元素及其精确坐标（PDF 点为单位，x0、top、x1、bottom）
- **lines**：定义行边界的横线
- **checkboxes**：识别为复选框的小方块（含中心坐标）
- **row_boundaries**：由横线推算的行顶/行底位置

**核对结果**：`form_structure.json` 里有有效标签（与表单字段对应的文本元素）就用**方案 A：基于结构的坐标**；PDF 是扫描件/图片型、几乎没有标签，用**方案 B：目视估计**。

---

## 方案 A：基于结构的坐标（首选）

适用于 `extract_form_structure.py` 在 PDF 中找到了文本标签的情况。

### A.1：分析结构

读取 form_structure.json，识别：

1. **标签组**：相邻文本元素拼成一个标签（如 "Last" + "Name"）
2. **行结构**：`top` 值相近的标签属于同一行
3. **字段列**：填写区从标签结束处开始（x0 = label.x1 + 间距）
4. **复选框**：直接用结构里的复选框坐标

**坐标系**：PDF 坐标，y=0 在页面**顶部**，y 向下增大。

### A.2：检查漏检元素

结构提取可能识别不出全部表单元素。常见情况：
- **圆形复选框**：只有方块会被识别为复选框
- **复杂图形**：装饰元素或非标准表单控件
- **浅色/淡化元素**：可能提取不到

如果 PDF 图片里有 form_structure.json 没有的字段，对这部分字段改用**目视分析**（见下文「混合方案」）。

### A.3：用 PDF 坐标创建 fields.json

对每个字段，从提取的结构推算填写坐标：

**文本字段：**
- entry x0 = label x1 + 5（标签后留小间距）
- entry x1 = 下一标签的 x0，或行边界
- entry top = 与标签 top 相同
- entry bottom = 下方行边界线，或 label bottom + 行高

**复选框：**
- 直接用 form_structure.json 里的复选框矩形坐标
- entry_bounding_box = [checkbox.x0, checkbox.top, checkbox.x1, checkbox.bottom]

用 `pdf_width` 和 `pdf_height`（表示 PDF 坐标系）创建 fields.json：
```json
{
  "pages": [
    {"page_number": 1, "pdf_width": 612, "pdf_height": 792}
  ],
  "form_fields": [
    {
      "page_number": 1,
      "description": "Last name entry field",
      "field_label": "Last Name",
      "label_bounding_box": [43, 63, 87, 73],
      "entry_bounding_box": [92, 63, 260, 79],
      "entry_text": {"text": "Smith", "font_size": 10}
    },
    {
      "page_number": 1,
      "description": "US Citizen Yes checkbox",
      "field_label": "Yes",
      "label_bounding_box": [260, 200, 280, 210],
      "entry_bounding_box": [285, 197, 292, 205],
      "entry_text": {"text": "X"}
    }
  ]
}
```

**重要**：使用 `pdf_width`/`pdf_height` 与 form_structure.json 的原始坐标。

### A.4：校验包围盒

填写前检查包围盒错误：
`python scripts/check_bounding_boxes.py fields.json`

它检查包围盒相交、以及填写框相对字号过小的问题。全部修复后再填。

---

## 方案 B：目视估计（回退）

适用于扫描件/图片型 PDF、结构提取找不到可用文本标签的情况（如所有文本显示为 "(cid:X)" 模式）。

### B.1：PDF 转图片

`python scripts/convert_pdf_to_images.py <input.pdf> <images_dir/>`

### B.2：初步识别字段

逐页查看图片，识别表单分区并**粗估**字段位置：
- 字段标签及其大致位置
- 填写区（供输入的横线、方框或空白）
- 复选框及其大致位置

每个字段记下大致像素坐标（此时不必精确）。

### B.3：放大精修（对精度至关重要）

对每个字段，在粗估位置周围裁剪一块区域，精修坐标。

**用 ImageMagick 生成放大裁剪图：**
```bash
magick <page_image> -crop <width>x<height>+<x>+<y> +repage <crop_output.png>
```

其中：
- `<x>, <y>` = 裁剪区左上角（用粗估值减去余量）
- `<width>, <height>` = 裁剪区尺寸（字段区域四周各留约 50px）

**示例**：精修估在 (100, 150) 附近的 "Name" 字段：
```bash
magick images_dir/page_1.png -crop 300x80+50+120 +repage crops/name_field.png
```

（若 `magick` 命令不可用，改用 `convert`，参数相同。）

**查看裁剪图**确定精确坐标：
1. 找到填写区起点像素（标签之后）
2. 找到填写区终点（下一字段或页边之前）
3. 找到填写横线/方框的上下沿

**把裁剪坐标换算回整图坐标：**
- full_x = crop_x + crop_offset_x
- full_y = crop_y + crop_offset_y

例：裁剪起点 (50, 120)，填写框在裁剪图内起于 (52, 18)：
- entry_x0 = 52 + 50 = 102
- entry_top = 18 + 120 = 138

**对每个字段重复**，相邻字段尽量合并进一次裁剪。

### B.4：用精修坐标创建 fields.json

用 `image_width` 和 `image_height`（表示图片坐标系）创建 fields.json：
```json
{
  "pages": [
    {"page_number": 1, "image_width": 1700, "image_height": 2200}
  ],
  "form_fields": [
    {
      "page_number": 1,
      "description": "Last name entry field",
      "field_label": "Last Name",
      "label_bounding_box": [120, 175, 242, 198],
      "entry_bounding_box": [255, 175, 720, 218],
      "entry_text": {"text": "Smith", "font_size": 10}
    }
  ]
}
```

**重要**：使用 `image_width`/`image_height` 与放大分析得到的精修像素坐标。

### B.5：校验包围盒

填写前检查包围盒错误：
`python scripts/check_bounding_boxes.py fields.json`

它检查包围盒相交、以及填写框相对字号过小的问题。全部修复后再填。

---

## 混合方案：结构 + 目视

适用于结构提取覆盖大部分字段但漏检部分元素（如圆形复选框、非常规控件）的情况。

1. form_structure.json 里检测到的字段用**方案 A**
2. **PDF 转图片**，对漏检字段做目视分析
3. 漏检字段用**放大精修**（方案 B 的方法）
4. **合并坐标**：来自结构提取的字段用 `pdf_width`/`pdf_height`；目视估计的字段必须把图片坐标换算成 PDF 坐标：
   - pdf_x = image_x * (pdf_width / image_width)
   - pdf_y = image_y * (pdf_height / image_height)
5. fields.json 里**统一坐标系**——全部换算成带 `pdf_width`/`pdf_height` 的 PDF 坐标

---

## 第二步：填写前校验

**填写前务必校验包围盒：**
`python scripts/check_bounding_boxes.py fields.json`

它检查：
- 包围盒相交（会导致文字重叠）
- 填写框相对指定字号过小

fields.json 里报出的错误全部修复后再继续。

## 第三步：填写表单

填写脚本自动检测坐标系并完成换算：
`python scripts/fill_pdf_form_with_annotations.py <input.pdf> fields.json <output.pdf>`

## 第四步：核验产出

把填写后的 PDF 转成图片，核验文字位置：
`python scripts/convert_pdf_to_images.py <output.pdf> <verify_images/>`

文字位置不对时：
- **方案 A**：检查是否用了 form_structure.json 的 PDF 坐标并配 `pdf_width`/`pdf_height`
- **方案 B**：检查图片尺寸是否一致、坐标是否为精确像素
- **混合**：检查目视估计字段的坐标换算是否正确
