#!/bin/sh
# Prints LICENSES.txt for the downloads: this plugin's own licenses, then those of the work it uses
cd "$(dirname "$0")/.."
printf 'UPRIGHT PIANO\nThe code is under the MIT License. The recorded piano sounds are under Creative Commons Attribution 4.0 (CC BY 4.0).\n\n\n======== The code ========\n\n'; cat LICENSE
printf '\n\n======== The piano sounds ========\n\n'; cat samples/LICENSE.txt; printf '\n'; cat LICENSE-CC-BY-4.0; printf '\n\n'; cat packaging/third-party-licenses.txt
