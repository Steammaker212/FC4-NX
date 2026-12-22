"""Which HOME tile is Far Cry 4? Prints how many times to press right from the first tile; exit 1 when it is not there.
HOME puts the last title played first, so a fixed place started another game (2026-12-22: the user's Mario game).
usage: python tools/fc4_home_tile.py <HOME screenshot, cursor on the first tile> [<icon crop>]
The crop is out/switch_runs/fc4_tile.png, 110x110 from a 1280x720 screenshot (game art: not in git)."""
import sys
import cv2

shot = cv2.imread(sys.argv[1])
icon = cv2.imread(sys.argv[2] if len(sys.argv) > 2 else 'out/switch_runs/fc4_tile.png')
if shot is None or icon is None or shot.shape[:2] != (720, 1280):
    sys.exit('no screenshot or no icon crop')
_, score, _, (x, _) = cv2.minMaxLoc(cv2.matchTemplate(shot[500:660], icon, cv2.TM_CCOEFF_NORMED))
if score < 0.85:
    sys.exit(f'Far Cry 4 is not among the HOME tiles (best match {score:.2f})')
print(round((x - 55) / 135))
