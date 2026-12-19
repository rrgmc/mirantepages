#!/bin/sh
# Assembles the website in build/site: site/, with the screenshots and the icon
# the repository already holds. pages.yml publishes the result.
set -eu

cd "$(dirname "$0")/.."
out=build/site
rm -rf "$out"
mkdir -p "$out"
cp site/* "$out/"
cp docs/images/main-window.png docs/images/main-window-dark.png "$out/"
cp resources/app/mirantepages.svg "$out/icon.svg"
cp resources/app/icons/mirantepages-256.png "$out/icon-256.png"
echo "The site is in $out."
