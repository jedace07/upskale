#!/usr/bin/env bash
# Prints the newest stable Upskale release and its Linux tarball for FlatPark's updater
set -euo pipefail

auth=()
if [[ -n "${GITHUB_TOKEN:-}" ]]; then
    auth=(-H "Authorization: Bearer $GITHUB_TOKEN")
fi

curl -fsSL "${auth[@]}" https://api.github.com/repos/jedace07/upskale/releases/latest | jq '
  (.tag_name | ltrimstr("v")) as $version
  | [.assets[] | select(.name == "upskale-linux-x86_64.tar.gz")] as $assets
  | if ($version | test("^[0-9]+\\.[0-9]+\\.[0-9]+$") | not) then error("Unexpected tag \(.tag_name)")
    elif (.published_at | type) != "string" then error("The release has no publish date")
    elif ($assets | length) != 1 then error("Expected one upskale-linux-x86_64.tar.gz asset")
    elif ($assets[0].browser_download_url
          | startswith("https://github.com/jedace07/upskale/releases/download/") | not)
      then error("Unexpected download URL")
    else {
      version: $version,
      releaseDate: .published_at[0:10],
      releaseUrl: .html_url,
      sources: [{filename: "upskale.tar.gz", url: $assets[0].browser_download_url, arch: "x86_64"}]
    }
    end'
