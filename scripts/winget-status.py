"""Return a stable Kitski tag only when WinGet needs a new submission."""
import json
import os
import re
import subprocess
from urllib.parse import urlencode


def api(path):
    return json.loads(subprocess.check_output(["gh", "api", path]))


def candidate(get=api):
    repo = "repos/microsoft/winget-pkgs"
    if not get(f"{repo}/pulls/512131")["merged_at"]:
        return None, "Waiting for the first Oryn manifest to merge (#512131)."

    release = get("repos/bong000/Kitski/releases/latest")
    tag = release["tag_name"]
    if release["draft"] or release["prerelease"] or not re.fullmatch(r"v[0-9]+\.[0-9]+\.[0-9]+", tag):
        return None, "No stable version tag."
    version = tag[1:]
    versions = get(f"{repo}/contents/manifests/b/bong000/Oryn")
    if not versions:
        raise ValueError("Missing WinGet package history")
    for entry in versions:
        name = entry["name"]
        if re.fullmatch(r"[0-9]+\.[0-9]+\.[0-9]+", name):
            if tuple(map(int, name.split("."))) >= tuple(map(int, version.split("."))):
                return None, "WinGet is current."

    query = "repo:microsoft/winget-pkgs is:pr is:open in:title \"bong000.Oryn\""
    pending = get("search/issues?" + urlencode({"q": query}))
    if pending["incomplete_results"]:
        raise RuntimeError("Could not verify pending WinGet submissions")
    if pending["total_count"]:
        return None, "An Oryn submission is already open."
    installer = "Kitski-Setup.exe" if tuple(map(int, version.split("."))) >= (0, 6, 0) else "Oryn-Setup.exe"
    url = f"https://github.com/bong000/Kitski/releases/download/{tag}/{installer}"
    if not any(a["browser_download_url"] == url and a["state"] == "uploaded" and a["size"] > 0
               for a in release["assets"]):
        raise ValueError(f"Missing {installer} for {tag}")
    return tag, f"Ready to submit {tag}."


if __name__ == "__main__":
    tag, message = candidate()
    print(message)
    if tag and "GITHUB_OUTPUT" in os.environ:
        with open(os.environ["GITHUB_OUTPUT"], "a", encoding="utf-8") as output:
            print(f"tag={tag}", f"version={tag[1:]}", sep="\n", file=output)
