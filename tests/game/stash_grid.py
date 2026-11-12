"""Count the cells of the stash grid in a screenshot of the open stash panel (#127). Pure Python on a game_ctl.Image.

The empty stash panel draws every cell with a thin bright border, so across the grid the mean grey level of each pixel
column (and row) peaks on the cell borders: a grid of N cells has N + 1 border peaks, each a few pixels wide. The
regions are fractions of the client, measured on a 1920x1080 client (D2R 3.3, HD graphics) where the 10x10 stash grid
spans x 160-654, y 211-705 with a 49 px pitch; the 4x6 Classic grid is narrower and shorter and shows 7 and 5 peaks.
"""

# Left stash panel, grid interior with a margin: borders sit inside, the panel frame and title lie outside.
COLS_BOX = (156 / 1920, 215 / 1080, 660 / 1920, 700 / 1080)  # x range to scan, rows to average over
ROWS_BOX = (165 / 1920, 205 / 1080, 650 / 1920, 712 / 1080)  # columns to average over, y range to scan
RISE = 1.15  # a border is a mean-grey peak above this multiple of the scan's mean
MERGE = 4  # peaks closer than this many pixels (a border is 2-3 px wide) are one border


def _groups(profile: list[float]) -> int:
    mean = sum(profile) / len(profile)
    hot = [i for i, v in enumerate(profile) if v > mean * RISE]
    if not hot:
        return 0
    return 1 + sum(1 for a, b in zip(hot, hot[1:]) if b - a > MERGE)


def cells(image) -> tuple[int, int]:
    """(columns, rows) of the stash grid drawn in image: border peaks minus one, each way."""
    l, t, r, b = image.box(*COLS_BOX)
    grey = image.grey_values((l, t, r, b))
    w, h = r - l, b - t
    cols = [sum(grey[y * w + x] for y in range(0, h, 3)) / len(range(0, h, 3)) for x in range(w)]
    l, t, r, b = image.box(*ROWS_BOX)
    grey = image.grey_values((l, t, r, b))
    w, h = r - l, b - t
    rows = [sum(grey[y * w + x] for x in range(0, w, 3)) / len(range(0, w, 3)) for y in range(h)]
    return max(_groups(cols) - 1, 0), max(_groups(rows) - 1, 0)
