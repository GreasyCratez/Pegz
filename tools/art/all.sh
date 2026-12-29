# every picture, one after the other (one graphics card). bash tools/art/all.sh
B="${BLENDER:-/c/Program Files/Blender Foundation/Blender 5.1/blender.exe}"; cd "$(dirname "$0")"
"$B" -b -P sprites.py 2>&1 | grep -E "Error|Traceback|line |Saved"
for n in title plain world0 world1 world2 world3 world4; do "$B" -b -P scenes.py -- $n 2>&1 | grep -E "Error|Traceback|line |Saved"; done
