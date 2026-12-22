"""Shelf packing of rectangles into power-of-two pages (at most 512 x 512, the GE's limit)."""


def _pow2(n, lo):
    p = lo
    while p < n:
        p *= 2
    return p


def pack(sizes, max_w=512, max_h=512, min_w=16, min_h=8):
    """sizes: list of (w, h). Returns (placements, pages): placements[i] = (page, x, y) and
    pages = [(w, h), ...], each a power of two shrunk to what the page uses. Rects of size 0 get
    (0, 0, 0) and take no space. Tallest first, left to right on shelves; a new page when full."""
    for (w, h) in sizes:
        if w > max_w or h > max_h:
            raise ValueError("rect %dx%d does not fit a %dx%d page" % (w, h, max_w, max_h))
    order = sorted(range(len(sizes)), key=lambda i: (-sizes[i][1], -sizes[i][0], i))
    place = [(0, 0, 0)] * len(sizes)
    pages = []            # [used_w, used_h, shelf_y, shelf_h, cursor_x]
    for i in order:
        w, h = sizes[i]
        if w == 0 or h == 0:
            continue
        done = False
        for pi, pg in enumerate(pages):
            if pg[4] + w <= max_w and pg[2] + max(pg[3], h) <= max_h:     # on the current shelf
                x, y = pg[4], pg[2]
                pg[4] += w; pg[3] = max(pg[3], h)
            elif pg[2] + pg[3] + h <= max_h:                               # a new shelf
                pg[2] += pg[3]; pg[3] = h; pg[4] = w
                x, y = 0, pg[2]
            else:
                continue
            pg[0] = max(pg[0], x + w); pg[1] = max(pg[1], y + h)
            place[i] = (pi, x, y)
            done = True
            break
        if not done:
            pages.append([w, h, 0, h, w])
            place[i] = (len(pages) - 1, 0, 0)
    if not pages:
        pages.append([0, 0, 0, 0, 0])
    return place, [(_pow2(pg[0], min_w), _pow2(pg[1], min_h)) for pg in pages]
