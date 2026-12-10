#!/usr/bin/env python3
"""Arcane Realms - download the third-party assets listed in Tools/asset_manifest.json.

Runs on your own computer with a stock Python 3.8+ (no extra packages):

    python Tools/fetch_assets.py                 # everything, 2K textures
    python Tools/fetch_assets.py --dry-run       # list what would be downloaded and how big it is
    python Tools/fetch_assets.py --resolution 4k # sharper textures (about 3x the download)
    python Tools/fetch_assets.py --skip-large    # leave out models over 150 MB
    python Tools/fetch_assets.py --freesound-key YOUR_KEY   # also fetch CC0 audio from freesound.org

Files go to SourceAssets/ (not committed to git). The Unreal editor imports them
from there the next time it starts (Content/Python/ww_import_assets.py).
Downloads are verified by MD5 and skipped when already present, so the script can
be re-run safely after an interruption.
"""
import argparse
import hashlib
import json
import os
import sys
import time
import urllib.error
import urllib.parse
import urllib.request

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
MANIFEST = os.path.join(ROOT, "Tools", "asset_manifest.json")
OUT = os.path.join(ROOT, "SourceAssets")
USER_AGENT = "ArcaneRealmsAssetFetch/1.0"
POLYHAVEN_API = "https://api.polyhaven.com"
AMBIENTCG_GET = "https://ambientcg.com/get?file={id}_{res}-JPG.zip"
FREESOUND_API = "https://freesound.org/apiv2"
LARGE_BYTES = 150 * 1024 * 1024


def http_get(url, retries=4):
    last = None
    for attempt in range(retries):
        try:
            request = urllib.request.Request(url, headers={"User-Agent": USER_AGENT})
            with urllib.request.urlopen(request, timeout=120) as response:
                return response.read()
        except urllib.error.HTTPError as error:
            if error.code in (400, 401, 403, 404):
                raise
            last = error
        except (urllib.error.URLError, TimeoutError, ConnectionError) as error:
            last = error
        time.sleep(2 ** attempt)
    raise last


def http_json(url):
    return json.loads(http_get(url).decode("utf-8"))


def md5_of(path):
    digest = hashlib.md5()
    with open(path, "rb") as handle:
        for block in iter(lambda: handle.read(1 << 20), b""):
            digest.update(block)
    return digest.hexdigest()


def download(url, dest, md5=None, size=None, retries=4):
    """Downloads url to dest. Returns 'cached' or 'downloaded'. Raises on failure."""
    if os.path.exists(dest) and (md5 is None or md5_of(dest) == md5) and (size is None or os.path.getsize(dest) == size):
        return "cached"
    os.makedirs(os.path.dirname(dest), exist_ok=True)
    partial = dest + ".part"
    last = None
    for attempt in range(retries):
        try:
            request = urllib.request.Request(url, headers={"User-Agent": USER_AGENT})
            with urllib.request.urlopen(request, timeout=120) as response, open(partial, "wb") as handle:
                for block in iter(lambda: response.read(1 << 20), b""):
                    handle.write(block)
            if md5 is not None and md5_of(partial) != md5:
                raise IOError("checksum mismatch for " + url)
            os.replace(partial, dest)
            return "downloaded"
        except (urllib.error.URLError, TimeoutError, ConnectionError, IOError) as error:
            last = error
            time.sleep(2 ** attempt)
    if os.path.exists(partial):
        os.remove(partial)
    raise last


def human(size):
    return "%.1f MB" % (size / 1e6)


class Job:
    def __init__(self, url, dest, md5, size):
        self.url, self.dest, self.md5, self.size = url, dest, md5, size


def pick_resolution(entry, wanted):
    """Returns the wanted resolution if the asset has it, else the best one below it."""
    order = ["8k", "4k", "2k", "1k"]
    for res in order[order.index(wanted):] + order[:order.index(wanted)][::-1]:
        if res in entry:
            return res
    raise KeyError("no usable resolution")


def texture_jobs(asset_id, kind, slot, resolution):
    """Base colour, DirectX normal and packed AO/roughness/metal maps for one Poly Haven texture."""
    files = http_json("%s/files/%s" % (POLYHAVEN_API, asset_id))
    jobs = []
    for map_name, suffix in (("Diffuse", "diff"), ("nor_dx", "nor"), ("arm", "arm")):
        if map_name not in files:
            raise KeyError("%s has no %s map" % (asset_id, map_name))
        res = pick_resolution(files[map_name], resolution)
        info = files[map_name][res]["jpg"]
        dest = os.path.join(OUT, "PolyHaven", kind, slot, "%s_%s.jpg" % (asset_id, suffix))
        jobs.append(Job(info["url"], dest, info.get("md5"), info.get("size")))
    return jobs


def ambientcg_texture(asset_id, kind, slot, resolution, dry_run=False):
    """Downloads an ambientCG material (CC0) and writes it in the same three maps as a Poly Haven
    texture: <id>_diff.jpg, <id>_nor.jpg (DirectX normal) and <id>_arm.jpg (R ambient occlusion,
    G roughness, B metal). Packing the ARM map needs Pillow (pip install pillow). Returns bytes."""
    import io
    import zipfile
    res = resolution.upper()
    folder = os.path.join(OUT, "PolyHaven", kind, slot)
    targets = [os.path.join(folder, "%s_%s.jpg" % (asset_id, s)) for s in ("diff", "nor", "arm")]
    if all(os.path.exists(t) for t in targets):
        return sum(os.path.getsize(t) for t in targets), "cached"
    if dry_run:
        return 0, "would"
    from PIL import Image  # noqa: E402  (only needed for ambientCG materials)
    data = http_get(AMBIENTCG_GET.format(id=asset_id, res=res))
    archive = zipfile.ZipFile(io.BytesIO(data))

    def member(tag):
        for name in archive.namelist():
            if name.lower().endswith(".jpg") and ("_" + tag.lower() + ".") in name.lower():
                return Image.open(io.BytesIO(archive.read(name)))
        return None

    color, normal, rough, ao = member("Color"), member("NormalDX"), member("Roughness"), member("AmbientOcclusion")
    if color is None or normal is None or rough is None:
        raise KeyError("%s: missing Color, NormalDX or Roughness map" % asset_id)
    os.makedirs(folder, exist_ok=True)
    color.convert("RGB").save(targets[0], quality=95)
    normal.convert("RGB").save(targets[1], quality=95)
    rough = rough.convert("L")
    ao = ao.convert("L").resize(rough.size) if ao is not None else Image.new("L", rough.size, 255)
    Image.merge("RGB", (ao, rough, Image.new("L", rough.size, 0))).save(targets[2], quality=95)
    return len(data), "downloaded"


def model_jobs(asset_id, slot, resolution):
    """The glTF, its buffers and its textures for one Poly Haven model."""
    files = http_json("%s/files/%s" % (POLYHAVEN_API, asset_id))
    res = pick_resolution(files["gltf"], resolution)
    entry = files["gltf"][res]["gltf"]
    base = os.path.join(OUT, "PolyHaven", "Models", slot, asset_id)
    jobs = [Job(entry["url"], os.path.join(base, asset_id + ".gltf"), entry.get("md5"), entry.get("size"))]
    for relative, info in entry.get("include", {}).items():
        jobs.append(Job(info["url"], os.path.join(base, *relative.split("/")), info.get("md5"), info.get("size")))
    # The glTF package carries cut-out maps (leaves, twigs, petals) as JPG, which has no
    # transparency, so Unreal draws nothing of them. Poly Haven's PNG of the same map has the
    # cut-out in its alpha channel: fetch it too; write_import_gltf points the model at it.
    for map_name in files:
        if map_name == "Alpha":       # one material: the plain "Diffuse" map carries the cut-out
            diff = files.get("Diffuse", {})
        elif map_name.endswith("_alpha"):
            diff = files.get(map_name[:-len("_alpha")] + "_diff", {})
        else:
            continue
        if res in diff and "png" in diff[res]:
            info = diff[res]["png"]
            name = info["url"].rsplit("/", 1)[-1]
            jobs.append(Job(info["url"], os.path.join(base, "textures", name), info.get("md5"), info.get("size")))
            # Some plants' colour PNG has no alpha channel: fetch the cut-out map as well, so
            # merge_alpha can put it in.
            if res in files[map_name] and "png" in files[map_name][res]:
                info = files[map_name][res]["png"]
                jobs.append(Job(info["url"], os.path.join(base, "textures", "_alpha_" + name), info.get("md5"), info.get("size")))
    return jobs


def merge_alpha(model_dir):
    """Writes the separate cut-out map into the alpha channel of a colour PNG that has none (Pillow)."""
    folder = os.path.join(model_dir, "textures")
    if not os.path.isdir(folder):
        return 0
    merged = 0
    for name in os.listdir(folder):
        if not name.startswith("_alpha_"):
            continue
        colour_path = os.path.join(folder, name[len("_alpha_"):])
        if not os.path.exists(colour_path):
            continue
        from PIL import Image  # noqa: E402
        colour = Image.open(colour_path)
        if colour.mode == "RGBA" and colour.getextrema()[3][0] < 255:
            continue
        alpha = Image.open(os.path.join(folder, name)).convert("L").resize(colour.size)
        rgba = colour.convert("RGB")
        rgba.putalpha(alpha)
        rgba.save(colour_path)
        merged += 1
    return merged


def _png_has_cutout(path):
    """True if a PNG has a real alpha channel with transparent parts (Pillow; False without it)."""
    try:
        from PIL import Image
    except ImportError:
        return False
    image = Image.open(path)
    return image.mode == "RGBA" and image.getextrema()[3][0] < 128


def write_import_gltf(source):
    """Writes <name>.import.gltf next to a downloaded glTF, adjusted for Unreal.

    Poly Haven marks leaf materials as alpha-BLEND. Unreal would import those as
    translucent, which breaks shadows, depth sorting and Nanite, so the copy that
    Unreal imports uses alpha-MASK (cut-out) instead. The original is untouched.
    """
    with open(source, encoding="utf-8") as handle:
        gltf = json.load(handle)
    changed = 0
    folder = os.path.dirname(source)
    for material in gltf.get("materials", []):
        if material.get("alphaMode") == "BLEND":
            material["alphaMode"] = "MASK"
            material.setdefault("alphaCutoff", 0.4)
            material["doubleSided"] = True
            changed += 1
        # Some plants are marked opaque although their colour map has a cut-out (grass_bermuda_01):
        # drawn opaque, the card's black surround shows. Mask them when a PNG with alpha exists.
        if material.get("alphaMode", "OPAQUE") == "OPAQUE":
            texture = material.get("pbrMetallicRoughness", {}).get("baseColorTexture")
            if texture is not None:
                uri = gltf["images"][gltf["textures"][texture["index"]]["source"]].get("uri", "")
                png = os.path.join(folder, uri[:-4] + ".png") if uri.lower().endswith(".jpg") else None
                if png and os.path.exists(png) and _png_has_cutout(png):
                    material["alphaMode"] = "MASK"
                    material.setdefault("alphaCutoff", 0.4)
                    material["doubleSided"] = True
                    changed += 1
        if material.get("alphaMode") == "MASK":
            # Use the PNG base colour (it holds the cut-out) where model_jobs fetched one.
            texture = material.get("pbrMetallicRoughness", {}).get("baseColorTexture")
            if texture is None:
                continue
            image = gltf["images"][gltf["textures"][texture["index"]]["source"]]
            uri = image.get("uri", "")
            if uri.lower().endswith(".jpg") and os.path.exists(os.path.join(folder, uri[:-4] + ".png")):
                image["uri"] = uri[:-4] + ".png"
                image["mimeType"] = "image/png"
                changed += 1
    target = source[:-len(".gltf")] + ".import.gltf"
    with open(target, "w", encoding="utf-8") as handle:
        json.dump(gltf, handle)
    return changed


def fetch_polyhaven(manifest, args, report):
    groups = []
    for layer in manifest["terrain_layers"]:
        groups.append((layer, "terrain layer", lambda a=layer: texture_jobs(a["id"], "Terrain", a["slot"], args.resolution)))
    for surface in manifest["surfaces"]:
        groups.append((surface, "surface", lambda a=surface: texture_jobs(a["id"], "Surfaces", a["slot"], args.resolution)))
    for model in manifest["models"]:
        groups.append((model, "model", lambda a=model: model_jobs(a["id"], a["slot"], args.resolution)))

    total = 0
    failures = 0
    for asset, kind, make_jobs in groups:
        if args.only and asset["id"] not in args.only and asset["slot"] not in args.only:
            continue
        label = "%-13s %-22s -> %s" % (kind, asset["id"], asset["slot"])
        if asset.get("source") == "ambientcg":
            try:
                size, state = ambientcg_texture(asset["id"], "Terrain" if kind == "terrain layer" else "Surfaces",
                                                asset["slot"], args.resolution, args.dry_run)
            except Exception as error:
                print("FAILED  %s  (%s)" % (label, error))
                failures += 1
                continue
            total += size
            print("%-7s %s  ambientCG, %s" % ("fetched" if state == "downloaded" else state, label, human(size)))
            report["polyhaven"].append({"id": asset["id"], "slot": asset["slot"], "kind": kind, "bytes": size, "source": "ambientcg"})
            continue
        try:
            jobs = make_jobs()
        except Exception as error:  # one bad asset must not stop the rest
            print("FAILED  %s  (%s)" % (label, error))
            failures += 1
            continue
        size = sum(job.size or 0 for job in jobs)
        if args.skip_large and size > LARGE_BYTES:
            print("skipped %s  %s (over 150 MB, --skip-large)" % (label, human(size)))
            continue
        total += size
        if args.dry_run:
            print("would   %s  %d files, %s" % (label, len(jobs), human(size)))
            continue
        try:
            states = [download(job.url, job.dest, job.md5, job.size) for job in jobs]
        except Exception as error:
            print("FAILED  %s  (%s)" % (label, error))
            failures += 1
            continue
        if kind == "model":
            merge_alpha(os.path.dirname(jobs[0].dest))
            write_import_gltf(jobs[0].dest)
        fresh = states.count("downloaded")
        print("%s %s  %d files, %s" % ("fetched" if fresh else "cached ", label, len(jobs), human(size)))
        report["polyhaven"].append({"id": asset["id"], "slot": asset["slot"], "kind": kind, "bytes": size})
    print("Poly Haven total: %s%s" % (human(total), " (dry run)" if args.dry_run else ""))
    return failures


def fetch_freesound(manifest, args, report):
    """Fills sound events with CC0 recordings chosen by search. Not hand-picked: audition the results."""
    events = {k: v for k, v in manifest["freesound_queries"].items() if not k.startswith("_")}
    folders = load_event_folders()
    failures = 0
    for event, spec in sorted(events.items()):
        if args.only and event not in args.only:
            continue
        folder = folders.get(event)
        if not folder:
            print("FAILED  %s (not in the game's event table)" % event)
            failures += 1
            continue
        wanted = folders_wanted().get(event, 1)
        dest_dir = os.path.join(OUT, "Audio", *folder.split("/"))
        existing = [f for f in os.listdir(dest_dir)] if os.path.isdir(dest_dir) else []
        if len([f for f in existing if f.lower().endswith((".wav", ".ogg", ".flac"))]) >= wanted:
            print("cached  %s" % event)
            continue
        duration = "duration:[%s TO %s]" % (spec.get("min_s", 0.15), spec.get("max_s", 30))
        params = {
            "query": spec["query"],
            "filter": 'license:"Creative Commons 0" ' + duration,
            "sort": "rating_desc",
            "fields": "id,name,username,license,duration,previews,url",
            "page_size": str(max(wanted, 5)),
            "token": args.freesound_key,
        }
        try:
            found = http_json("%s/search/text/?%s" % (FREESOUND_API, urllib.parse.urlencode(params))).get("results", [])
        except Exception as error:
            print("FAILED  %s (%s)" % (event, error))
            failures += 1
            continue
        if args.dry_run:
            print("would   %s: %d of %d wanted found for '%s'" % (event, min(len(found), wanted), wanted, spec["query"]))
            continue
        got = 0
        for sound in found[:wanted]:
            url = sound.get("previews", {}).get("preview-hq-ogg")
            if not url:
                continue
            try:
                download(url, os.path.join(dest_dir, "freesound_%d.ogg" % sound["id"]))
            except Exception as error:
                print("        could not fetch freesound %s (%s)" % (sound["id"], error))
                continue
            got += 1
            report["freesound"].append({"event": event, "id": sound["id"], "name": sound["name"], "author": sound["username"],
                                        "license": sound["license"], "url": sound.get("url", "")})
        print("%s %s: %d of %d" % ("fetched" if got else "EMPTY  ", event, got, wanted))
        if not got:
            failures += 1
    return failures


def _event_table():
    """Reads the sound event table straight from the game source so the two cannot drift apart."""
    import re
    path = os.path.join(ROOT, "Source", "ArcaneRealms", "Audio", "WWAudioDirector.cpp")
    with open(path, encoding="utf-8") as handle:
        source = handle.read()
    table = source[source.index("GEventTable[] ="):source.index("bool IsPlaying")]
    return re.findall(r'\{\s*TEXT\("([^"]+)"\),\s*TEXT\("([^"]+)"\),[^T]*?(\d+),\s*TEXT\("[^"]+"\)\s*\}', table)


def load_event_folders():
    return {name: folder for name, folder, _ in _event_table()}


def folders_wanted():
    return {name: int(count) for name, _, count in _event_table()}


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--resolution", default="2k", choices=["1k", "2k", "4k", "8k"], help="texture resolution (default 2k)")
    parser.add_argument("--dry-run", action="store_true", help="list downloads and sizes without downloading")
    parser.add_argument("--skip-large", action="store_true", help="skip assets over 150 MB")
    parser.add_argument("--only", nargs="*", help="only these asset ids, slots or sound events")
    parser.add_argument("--freesound-key", help="freesound.org API key: also fetch CC0 audio for the sound events")
    parser.add_argument("--no-polyhaven", action="store_true", help="skip the Poly Haven visual assets")
    args = parser.parse_args()

    with open(MANIFEST, encoding="utf-8") as handle:
        manifest = json.load(handle)

    report = {"polyhaven": [], "freesound": []}
    failures = 0
    if not args.no_polyhaven:
        failures += fetch_polyhaven(manifest, args, report)
    if args.freesound_key:
        failures += fetch_freesound(manifest, args, report)

    if not args.dry_run:
        os.makedirs(OUT, exist_ok=True)
        report_path = os.path.join(OUT, "fetch_report.json")
        previous = {"polyhaven": [], "freesound": []}
        if os.path.exists(report_path):
            try:
                with open(report_path, encoding="utf-8") as handle:
                    previous = json.load(handle)
            except ValueError:
                pass
        # Keep credits for sounds fetched on earlier runs.
        known = {(s["event"], s["id"]) for s in report["freesound"]}
        report["freesound"] += [s for s in previous.get("freesound", []) if (s["event"], s["id"]) not in known]
        with open(report_path, "w", encoding="utf-8") as handle:
            json.dump(report, handle, indent=1)
        print("Wrote %s" % os.path.relpath(report_path, ROOT))
        print("Next: open the project in Unreal. The editor imports new files from SourceAssets/ on startup.")

    if failures:
        print("%d item(s) failed; re-run to retry." % failures)
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main())
