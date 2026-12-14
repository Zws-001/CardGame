"""Generate the project asset inventory from cached research data.

This script never copies game artwork into Resources/. Curated preview files are
read from .asset-research/restricted-preview, which is ignored by Git.
"""

from __future__ import annotations

import csv
import json
from pathlib import Path

try:
    from PIL import Image, ImageDraw, ImageFont
except ImportError:  # Preview generation is optional; catalog generation remains possible.
    Image = None
    ImageDraw = None
    ImageFont = None


ROOT = Path(__file__).resolve().parents[1]
RESEARCH = ROOT / ".asset-research"
PREVIEW_ROOT = RESEARCH / "restricted-preview"
OUT = ROOT / "docs" / "assets"
GAME_VERSION = "v0.111.1"

LICENSE_NAME = "Mega Crit game artwork"
USAGE_SCOPE = "COURSE_PROJECT"

CATEGORY_DESCRIPTIONS = {
    "relics": "宝箱、奖励和遗物栏图标",
    "rest_site": "营火场景、角色休息姿态及休息/锻造/愈合选项",
    "map_nodes": "地图节点、未知节点、宝箱和 Boss 标记",
    "characters": "角色头像、战斗姿态和休息姿态",
    "monsters": "普通怪物、精英和 Boss 渲染图",
    "cards": "完整卡牌渲染和升级态卡图",
    "scenes": "战斗、环境、主菜单和 Boss 背景",
    "ui": "地图底板、按钮、边框和通用界面图形",
}

CURATED = {
    "relics": {
        "anchor": "宝箱遗物栏图标",
        "lantern": "宝箱遗物栏图标",
        "akabeko": "宝箱遗物栏图标",
        "blood_vial": "宝箱遗物栏图标",
        "bag_of_preparation": "宝箱遗物栏图标",
        "vajra": "宝箱遗物栏图标",
        "kunai": "宝箱遗物栏图标",
        "ice_cream": "宝箱遗物栏图标",
        "mummified_hand": "宝箱遗物栏图标",
        "orichalcum": "宝箱遗物栏图标",
        "membership_card": "商店和宝箱遗物图标",
        "pendulum": "宝箱遗物栏图标",
        "ring_of_the_snake": "静默猎手初始遗物图标",
        "shuriken": "攻击计数触发遗物图标",
        "ornamental_fan": "攻击计数触发遗物图标",
        "snecko_skull": "中毒触发遗物图标",
    },
    "rest_site": {
        "rest_ironclad": "营火角色休息姿态",
        "rest_silent": "营火角色休息姿态",
        "option_heal": "营火 - 休息选项",
        "option_smith": "营火 - 锻造选项",
        "option_mend": "营火 - 愈合队友选项",
        "option_outline": "营火选项底板",
    },
    "map_nodes": {
        "map_monster": "普通战斗节点",
        "map_elite": "精英战斗节点",
        "map_shop": "商店节点",
        "map_chest": "宝箱节点",
        "map_rest": "营火节点",
        "map_unknown": "未知事件节点",
        "map_chest_boss": "Boss 节点",
    },
    "characters": {
        "character_icon_ironclad": "队伍头像和身份标记",
        "character_icon_silent": "队伍头像和身份标记",
        "combat_ironclad": "战斗角色立绘",
        "combat_silent": "战斗角色立绘",
    },
    "monsters": {
        "byrdonis": "Boss 或怪物展示",
        "ceremonial_beast": "Boss 展示",
        "frog_knight": "普通怪物展示",
        "kaiser_crab": "Boss 展示",
    },
    "cards": {
        "bludgeon": "卡牌插画和完整卡面",
        "backflip": "卡牌插画和完整卡面",
    },
    "scenes": {
        "overgrowth": "第一幕环境背景",
        "underdocks": "环境背景",
        "hive": "环境背景",
        "ceremonial_beast_boss": "Boss 战背景",
    },
    "ui": {
        "map_node_background": "地图节点底板",
    },
}


def load_json(name: str):
    return json.loads((RESEARCH / name).read_text(encoding="utf-8"))


def chinese_names(items, image_key: str) -> dict[str, str]:
    names = {}
    for item in items:
        url = item.get(image_key)
        if url:
            names[Path(url).stem] = item.get("name", Path(url).stem)
    return names


def inspect_image(path: Path) -> dict:
    if Image is None:
        raise RuntimeError(
            "Pillow is required to inspect images and regenerate previews. "
            "Install Pillow in D:/python or run the existing checked-in catalog."
        )
    with Image.open(path) as image:
        return {
            "width": image.width,
            "height": image.height,
            "mode": image.mode,
            "format": image.format,
            "bytes": path.stat().st_size,
        }


def cdn_rel_path(static_path: str) -> str:
    prefix = "/static/images/"
    if static_path.startswith(prefix):
        return "https://cdn.spire-codex.com/" + static_path[len(prefix) :]
    if static_path.startswith("http"):
        return static_path
    return "https://cdn.spire-codex.com/" + static_path.lstrip("/")


def curated_source_url(category: str, stem: str) -> str:
    if category == "relics":
        return f"https://cdn.spire-codex.com/relics/{stem}.webp"
    if category == "map_nodes":
        return f"https://cdn.spire-codex.com/ui/map_nodes/{stem}.webp"
    if category == "characters":
        return f"https://cdn.spire-codex.com/characters/{stem}.webp"
    if category == "monsters":
        return f"https://cdn.spire-codex.com/monsters/{stem}.webp"
    if category == "cards":
        return f"https://cdn.spire-codex.com/cards-full/stable/{stem}.webp"
    if category == "scenes":
        return f"https://cdn.spire-codex.com/game/{GAME_VERSION}/backgrounds/{stem}.webp"
    if category == "ui":
        return f"https://cdn.spire-codex.com/ui/map_nodes/{stem}.webp"
    if category == "rest_site" and stem.startswith("rest_"):
        return f"https://cdn.spire-codex.com/characters/{stem}.webp"
    if category == "rest_site":
        return f"res://images/ui/rest_site/{stem}.png"
    return ""


def build_curated(display_names: dict[str, dict[str, str]]) -> list[dict]:
    records = []
    for category, files in CURATED.items():
        folder = PREVIEW_ROOT / category
        for stem, purpose in files.items():
            path = folder / f"{stem}.webp"
            if not path.exists():
                continue
            details = inspect_image(path)
            records.append(
                {
                    "assetId": f"{category}:{stem}",
                    "name": display_names.get(category, {}).get(stem, stem),
                    "technicalName": stem,
                    "category": category,
                    "purpose": purpose,
                    "source": (
                        "Installed game PCK via GDRE"
                        if category == "rest_site" and not stem.startswith("rest_")
                        else "Spire Codex CDN"
                    ),
                    "sourceUrl": curated_source_url(category, stem),
                    "sourceVersion": GAME_VERSION,
                    "width": details["width"],
                    "height": details["height"],
                    "format": details["format"],
                    "colorMode": details["mode"],
                    "fileBytes": details["bytes"],
                    "transparentBackground": details["mode"] == "RGBA",
                    "license": LICENSE_NAME,
                    "usageScope": USAGE_SCOPE,
                    "sharingStatus": "COURSE_TEAM_COLLABORATION",
                    "projectPath": f"Resources/asset-library/{category}/{path.name}",
                    "localPreviewPath": path.relative_to(PREVIEW_ROOT).as_posix(),
                }
            )
    return records


def write_csv(path: Path, fieldnames: list[str], rows: list[dict]) -> None:
    path.parent.mkdir(parents=True, exist_ok=True)
    with path.open("w", newline="", encoding="utf-8-sig") as handle:
        writer = csv.DictWriter(handle, fieldnames=fieldnames)
        writer.writeheader()
        writer.writerows(rows)


def font(size: int) -> ImageFont.FreeTypeFont:
    candidates = [
        Path("C:/Windows/Fonts/msyh.ttc"),
        Path("C:/Windows/Fonts/segoeui.ttf"),
        Path("C:/Windows/Fonts/arial.ttf"),
    ]
    for candidate in candidates:
        if candidate.exists():
            return ImageFont.truetype(str(candidate), size)
    return ImageFont.load_default()


def fit_image(image: Image.Image, width: int, height: int) -> Image.Image:
    image = image.convert("RGBA")
    image.thumbnail((width, height), Image.Resampling.LANCZOS)
    return image


def contact_sheet(
    category: str,
    display_names: dict[str, dict[str, str]],
    columns: int,
    cell_width: int,
    cell_height: int,
    output_name: str,
    title: str,
) -> Path:
    items = list(CURATED[category].keys())
    rows = (len(items) + columns - 1) // columns
    header = 72
    sheet = Image.new(
        "RGB",
        (columns * cell_width, header + rows * cell_height),
        (239, 231, 215),
    )
    draw = ImageDraw.Draw(sheet)
    title_font = font(28)
    label_font = font(16)
    small_font = font(13)
    draw.text((22, 17), title, fill=(48, 33, 25), font=title_font)
    draw.text(
        (22, 49),
        "COURSE PROJECT ASSET PREVIEW",
        fill=(145, 45, 38),
        font=small_font,
    )
    for index, stem in enumerate(items):
        path = PREVIEW_ROOT / category / f"{stem}.webp"
        if not path.exists():
            continue
        row, column = divmod(index, columns)
        x = column * cell_width
        y = header + row * cell_height
        draw.rounded_rectangle(
            (x + 6, y + 6, x + cell_width - 6, y + cell_height - 6),
            radius=10,
            fill=(248, 241, 229),
            outline=(159, 133, 105),
            width=2,
        )
        with Image.open(path) as source:
            preview = fit_image(source, cell_width - 28, cell_height - 64)
        px = x + (cell_width - preview.width) // 2
        py = y + 15 + (cell_height - 64 - preview.height) // 2
        sheet.paste(preview, (px, py), preview)
        name = display_names.get(category, {}).get(stem, stem)
        draw.text(
            (x + cell_width // 2, y + cell_height - 42),
            name,
            fill=(48, 33, 25),
            font=label_font,
            anchor="ma",
        )
        draw.text(
            (x + cell_width // 2, y + cell_height - 21),
            stem,
            fill=(111, 88, 69),
            font=small_font,
            anchor="ma",
        )
    output = PREVIEW_ROOT / "previews" / output_name
    output.parent.mkdir(parents=True, exist_ok=True)
    sheet.save(output, quality=92)
    print(output)
    return output


def generate_preview_html(records: list[dict]) -> None:
    groups: dict[str, list[dict]] = {}
    for record in records:
        groups.setdefault(record["category"], []).append(record)
    sections = []
    for category, items in groups.items():
        cards = []
        for item in items:
            cards.append(
                f"""
                <article>
                  <div class="thumb"><img src="{item['localPreviewPath']}" alt=""></div>
                  <h3>{item['name']}</h3>
                  <code>{item['technicalName']}</code>
                  <p>{item['purpose']}</p>
                  <p>{item['width']}×{item['height']} · {item['format']} ·
                     {item['colorMode']}</p>
                  <p class="blocked">不可再分发 / 仅本地研究</p>
                </article>
                """
            )
        sections.append(
            f"""
            <section>
              <h2>{category} · {CATEGORY_DESCRIPTIONS[category]}</h2>
              <div class="grid">{''.join(cards)}</div>
            </section>
            """
        )
    html = f"""<!doctype html>
<html lang="zh-CN">
<meta charset="utf-8">
<title>杀戮尖塔2 素材预览</title>
<style>
body{{font-family:"Microsoft YaHei",sans-serif;background:#efe7d7;color:#30211a;
margin:0;padding:28px}}
h1{{margin:0}} .warning{{background:#8f2d26;color:#fff;padding:12px 16px;
border-radius:8px;margin:16px 0 24px}}
section{{margin:32px 0}} .grid{{display:grid;grid-template-columns:
repeat(auto-fill,minmax(190px,1fr));gap:14px}}
article{{background:#faf4e9;border:1px solid #9f8569;border-radius:10px;
padding:12px}} .thumb{{height:160px;display:flex;align-items:center;
justify-content:center;background:
linear-gradient(45deg,#e5dac7 25%,transparent 25%) 0 0/18px 18px,
linear-gradient(45deg,transparent 75%,#e5dac7 75%) 0 0/18px 18px,
linear-gradient(45deg,transparent 75%,#e5dac7 75%) 9px -9px/18px 18px,
linear-gradient(45deg,#e5dac7 25%,#f4ecdd 25%) 9px 9px/18px 18px}}
img{{max-width:100%;max-height:150px}} h3{{margin:10px 0 4px}}
p{{margin:5px 0;font-size:13px}} code{{font-size:12px;color:#6f5845}}
.blocked{{color:#8f2d26;font-weight:700}}
</style>
<h1>杀戮尖塔2 素材预览</h1>
<div class="warning">课程项目原作素材预览。素材来源与尺寸记录在 catalog.json。</div>
{''.join(sections)}
</html>"""
    (PREVIEW_ROOT / "preview.html").write_text(html, encoding="utf-8")


def main() -> None:
    if Image is None:
        raise SystemExit(
            "Pillow is not installed. Existing catalog and previews can still be "
            "inspected; install Pillow before regenerating them."
        )
    OUT.mkdir(parents=True, exist_ok=True)
    relics = load_json("relics-zhs.json")
    monsters = load_json("monsters-zhs.json")
    cards = load_json("cards-zhs.json")
    characters = load_json("characters-zhs.json")
    image_index = load_json("images-index.json")

    display_names = {
        "relics": chinese_names(relics, "image_url"),
        "monsters": chinese_names(monsters, "image_url"),
        "cards": chinese_names(cards, "image_url_card"),
        "characters": chinese_names(characters, "image_url"),
        "rest_site": {
            "rest_ironclad": "铁甲战士休息",
            "rest_silent": "静默猎手休息",
            "option_heal": "休息",
            "option_smith": "锻造",
            "option_mend": "愈合",
            "option_outline": "营火选项底板",
        },
        "map_nodes": {
            "map_monster": "普通战斗",
            "map_elite": "精英战斗",
            "map_shop": "商店",
            "map_chest": "宝箱",
            "map_rest": "营火",
            "map_unknown": "未知事件",
            "map_chest_boss": "Boss",
        },
        "scenes": {
            "overgrowth": "蔓生区",
            "underdocks": "下层码头",
            "hive": "蜂巢",
            "ceremonial_beast_boss": "仪式兽 Boss",
        },
        "ui": {"map_node_background": "地图节点底板"},
    }

    curated = build_curated(display_names)
    card_rows = []
    for item in cards:
        card_rows.append(
            {
                "id": item.get("id", ""),
                "name": item.get("name", ""),
                "type": item.get("type", ""),
                "rarity": item.get("rarity", ""),
                "baseImageUrl": item.get("image_url_card") or "",
                "upgradedImageUrl": item.get("image_url_card_upg") or "",
                "format": "WebP",
                "observedDimensions": "400x520",
                "license": LICENSE_NAME,
                "usageScope": USAGE_SCOPE,
            }
        )
    write_csv(
        OUT / "cards.csv",
        list(card_rows[0].keys()) if card_rows else [],
        card_rows,
    )

    relic_rows = [
        {
            "id": item.get("id", ""),
            "name": item.get("name", ""),
            "rarity": item.get("rarity", ""),
            "imageUrl": cdn_rel_path(item.get("image_url", "")),
            "format": "WebP",
            "observedDimensions": "256x256",
            "license": LICENSE_NAME,
            "usageScope": USAGE_SCOPE,
        }
        for item in relics
    ]
    write_csv(
        OUT / "relics.csv",
        list(relic_rows[0].keys()) if relic_rows else [],
        relic_rows,
    )

    monster_rows = [
        {
            "id": item.get("id", ""),
            "name": item.get("name", ""),
            "type": item.get("type", ""),
            "imageUrl": cdn_rel_path(item.get("image_url", "")),
            "format": "WebP",
            "observedDimensions": "512x512",
            "license": LICENSE_NAME,
            "usageScope": USAGE_SCOPE,
        }
        for item in monsters
    ]
    write_csv(
        OUT / "monsters.csv",
        list(monster_rows[0].keys()) if monster_rows else [],
        monster_rows,
    )

    character_rows = [
        {
            "id": item.get("id", ""),
            "name": item.get("name", ""),
            "imageUrl": cdn_rel_path(item.get("image_url", "")),
            "animationUrl": item.get("animation_url", ""),
            "format": "WebP/WebP animation",
            "observedDimensions": "Portraits vary; combat/rest assets are 512x512",
            "license": LICENSE_NAME,
            "usageScope": USAGE_SCOPE,
        }
        for item in characters
    ]
    write_csv(
        OUT / "characters.csv",
        list(character_rows[0].keys()) if character_rows else [],
        character_rows,
    )

    background_set = next(
        item
        for item in image_index
        if item["id"] == f"game-backgrounds-{GAME_VERSION}"
    )
    background_rows = [
        {
            "filename": item["filename"],
            "url": item["url"],
            "format": "WebP",
            "observedDimensions": "1920x1080",
            "license": LICENSE_NAME,
            "usageScope": USAGE_SCOPE,
        }
        for item in background_set["images"]
    ]
    write_csv(
        OUT / "backgrounds.csv",
        list(background_rows[0].keys()) if background_rows else [],
        background_rows,
    )

    write_csv(
        OUT / "curated-assets.csv",
        list(curated[0].keys()) if curated else [],
        curated,
    )

    catalog = {
        "generatedFrom": {
            "spireCodexSite": "https://spire-codex.com",
            "spireCodexRepository": "https://github.com/ptrlrd/spire-codex",
            "installedGame": "D:/steam/steamapps/common/Slay the Spire 2",
            "gameVersion": GAME_VERSION,
            "gameBuildCommit": "cc1f9462",
        },
        "licenses": {
            "spireCodexSource": "PolyForm Noncommercial 1.0.0",
            "spireCodexApi": "Free community API use within published limits",
            "gameArtwork": LICENSE_NAME,
            "releaseDecision": (
                "Selected artwork is included for course learning, research, "
                "and team collaboration."
            ),
        },
        "categorySummary": {
            "relics": len(relic_rows),
            "cards": len(card_rows),
            "monsters": len(monster_rows),
            "characters": len(character_rows),
            "backgrounds": len(background_rows),
            "curatedResearchAssets": len(curated),
        },
        "assetSets": [
            {
                "id": item["id"],
                "name": item["name"],
                "count": item["count"],
                "formats": item["formats"],
                "version": item.get("browse", {}).get("version"),
            }
            for item in image_index
            if item.get("browse", {}).get("version") == GAME_VERSION
        ],
        "curatedAssets": curated,
    }
    (OUT / "catalog.json").write_text(
        json.dumps(catalog, ensure_ascii=False, indent=2),
        encoding="utf-8",
    )

    contact_sheet(
        "relics",
        display_names,
        4,
        250,
        290,
        "treasure-relic-preview.jpg",
        "Treasure Relic Preview",
    )
    contact_sheet(
        "rest_site",
        display_names,
        3,
        330,
        300,
        "rest-site-preview.jpg",
        "Rest Site Preview",
    )
    contact_sheet(
        "map_nodes",
        display_names,
        4,
        260,
        250,
        "map-node-preview.jpg",
        "Map Node Preview",
    )
    contact_sheet(
        "characters",
        display_names,
        4,
        300,
        350,
        "character-preview.jpg",
        "Character Preview",
    )
    contact_sheet(
        "monsters",
        display_names,
        4,
        300,
        350,
        "monster-preview.jpg",
        "Monster Preview",
    )
    contact_sheet(
        "scenes",
        display_names,
        2,
        520,
        360,
        "scene-preview.jpg",
        "Scene Preview",
    )
    generate_preview_html(curated)

    print(f"Curated records: {len(curated)}")
    print(f"Course project assets: {len(curated)}")


if __name__ == "__main__":
    main()
