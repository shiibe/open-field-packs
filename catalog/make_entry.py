"""Writes catalog/<pack>.json, the Open Field catalog entry, from the committed pack and thumbnail.
Commit and push first, then from the repository root: python3 -I catalog/make_entry.py hypersaw
--draft fills a placeholder commit so the entry can be checked before the repository is public.
--changes writes every pack's packs/<pack>/changes.json, the install page's "what's new", from the site's changelogs;
the page reads it from the default branch, so commit and push it, with no new entry needed."""
import hashlib
import json
import os
import re
import subprocess
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
FACTS = {
    "hypersaw": {
        "categories": ["synths"],
        "description": "A supersaw synth with up to seven detuned saws per voice, plus a sub, noise, an octave stack and a lowpass filter.",
    },
    "pump": {
        "categories": ["effects"],
        "description": "A volume pump that ducks your sound in time with the tempo, like sidechaining to a kick, from once a bar to every 1/16.",
    },
    "flamingo": {
        "categories": ["effects"],
        "description": "A flanger that sweeps like a jet, swoops through zero or rings on a note, free or in time with the tempo.",
    },
    "footage": {
        "categories": ["effects"],
        "description": "A chorus that sounds like a worn VHS tape, from a clean stereo chorus to a slow, wobbly warble.",
    },
    "smash": {
        "categories": ["effects"],
        "description": "A multiband compressor that pushes loud parts down and pulls quiet parts up in the lows, mids and highs.",
    },
    "roll": {
        "categories": ["sequencing"],
        "description": "An eight-bar piano roll sequencer for the synth and the drum.",
    },
    "soda": {
        "categories": ["synths"],
        "description": "A cute synth that goes from a soft square to a saw to a glassy bell, with 12 presets.",
    },
    "laundromat": {
        "categories": ["effects"],
        "description": "A delay where each echo comes back a little more washed out than the last, until the tail turns into reverb.",
    },
}


def git(*args):
    return subprocess.run(["git", "-C", ROOT, *args], check=True, capture_output=True).stdout


def committed(path, draft):
    data = open(os.path.join(ROOT, path), "rb").read()
    if not draft and git("show", "HEAD:" + path) != data:
        sys.exit("%s differs from HEAD: commit it before writing the entry" % path)
    return {"sha256": hashlib.sha256(data).hexdigest(), "bytes": len(data)}


def header(path):
    tools = os.path.join(ROOT, "open-field", "tools")
    out = subprocess.run([sys.executable, "-I", "pack_build.py", "check", "--pack", os.path.join(ROOT, path)],
                         cwd=tools, check=True, capture_output=True, text=True).stdout
    return json.loads(out[out.index("{"):out.rindex("}") + 1])


def changes_path(name):
    return "packs/%s/changes.json" % name


def write_changes(name):
    log = json.load(open(os.path.join(ROOT, "site", "src", "content", "packs", "%s.json" % name)))["changelog"]
    notes = [{"version": int(v.lstrip("v")), "items": items} for v, items in log]
    assert 1 <= len(notes) <= 30 and len({n["version"] for n in notes}) == len(notes)
    for n in notes:
        assert 1 <= len(n["items"]) <= 8 and all(1 <= len(i) <= 160 and i.isascii() and i.strip() for i in n["items"]), n
    with open(os.path.join(ROOT, changes_path(name)), "w") as f:
        json.dump({"changes": notes}, f, indent=2)
        f.write("\n")


def main():
    if "--changes" in sys.argv:
        for name in FACTS:
            write_changes(name)
            print("wrote " + changes_path(name))
        return
    args = [a for a in sys.argv[1:] if a != "--draft"]
    draft = "--draft" in sys.argv
    name = args[0] if args else "hypersaw"
    pack, thumb = "site/public/packs/%s.pack" % name, "thumbs/%s.png" % name
    head = header(pack)
    recipe = json.load(open(os.path.join(ROOT, "packs", name, "recipe.json")))
    if head["name"] != name or head["version"] != recipe["version"]:
        sys.exit("the pack's header (%s v%s) is not the recipe's (%s v%s): rebuild with ./build.sh %s"
                 % (head["name"], head["version"], recipe["name"], recipe["version"], name))
    if draft:
        login = subprocess.run(["gh", "api", "user", "--jq", ".login"], capture_output=True, text=True).stdout.strip()
        repository, commit = "https://github.com/%s/open-field-packs" % login, "0" * 40
    else:
        remote = git("remote", "get-url", "origin").decode().strip()
        found = re.match(r"(?:https://github\.com/|git@github\.com:)([^/]+)/(.+?)(?:\.git)?$", remote)
        if not found:
            sys.exit("origin is not a GitHub repository: %s" % remote)
        login, repository = found.group(1), "https://github.com/%s/%s" % (found.group(1), found.group(2))
        commit = git("rev-parse", "HEAD").decode().strip()
        if git("branch", "-r", "--contains", commit).strip() == b"":
            sys.exit("HEAD is not pushed yet: push it so the install page can fetch it")
    card = recipe["card"]
    entry = {
        "id": name,
        "author": login,
        "status": "listed",
        "categories": FACTS[name]["categories"],
        "description": FACTS[name]["description"],
        "repository": repository,
        "commit": commit,
        "path": pack,
        **committed(pack, draft),
        "version": head["version"],
        "firmware": "1.7.3",
        "places": head["entries"],
        "needs": [],
        "level": card["level"],
        "folders": [{"name": f["name"], "place": f["place"]} for f in card.get("folders", [])],
        "picture": {"path": thumb, **committed(thumb, draft)},
        "changes": {"path": changes_path(name)},
    }
    assert len(entry["description"]) <= 140 and entry["description"].isascii()
    out = os.path.join(ROOT, "catalog", "%s.json" % name)
    with open(out, "w") as f:
        json.dump(entry, f, indent=2)
        f.write("\n")
    print("wrote catalog/%s.json%s" % (name, " (DRAFT: placeholder commit, not for a pull request)" if draft else ""))


if __name__ == "__main__":
    main()
