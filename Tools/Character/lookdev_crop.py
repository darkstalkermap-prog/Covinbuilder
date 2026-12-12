"""Cut the lookdev stills to their frames and turn frame sequences into short clips.

    python Tools/Character/lookdev_crop.py <lookdev folder>

The lookdev director (Source/ArcaneRealms/Lookdev) takes stills at the window's own 16:9 shape, two or three times its
size, so the camera's projection is exactly the one it set; shots.csv says the frame (width x height) to cut from the
middle of each. Cut stills are written as <name>.jpg next to the .png. Frame sequences (<name>/f_000.png ...) become
<name>.mp4 (H.264 through PyAV) and <name>.gif.
"""
import csv
import glob
import os
import sys

from PIL import Image


def crop(path, w, h):
    im = Image.open(path).convert('RGB')
    W, H = im.size
    # largest W:H frame in the middle
    if W / H > w / h:
        cw, ch = int(H * w / h), H
    else:
        cw, ch = W, int(W * h / w)
    x, y = (W - cw) // 2, (H - ch) // 2
    out = im.crop((x, y, x + cw, y + ch))
    if ch > h:
        out = out.resize((w, h), Image.LANCZOS)
    return out


def clip(folder, name, fps):
    frames = sorted(glob.glob(os.path.join(folder, name, 'f_*.png')))
    if not frames:
        return
    ims = [Image.open(f).convert('RGB') for f in frames]
    try:
        import av
        out = av.open(os.path.join(folder, name + '.mp4'), 'w')
        st = out.add_stream('libx264' if 'libx264' in av.codecs_available else 'mpeg4', rate=int(fps))
        st.width, st.height = ims[0].size[0] // 2 * 2, ims[0].size[1] // 2 * 2
        st.pix_fmt = 'yuv420p'
        if st.codec_context.name == 'libx264':
            st.options = {'crf': '18'}
        for loop in range(2):
            for im in ims:
                for p in st.encode(av.VideoFrame.from_image(im.crop((0, 0, st.width, st.height)))):
                    out.mux(p)
        for p in st.encode():
            out.mux(p)
        out.close()
    except Exception as e:   # no PyAV: the GIF still shows the motion
        print('no mp4:', e)
    small = [im.resize((im.width // 2, im.height // 2), Image.LANCZOS) for im in ims]
    small[0].save(os.path.join(folder, name + '.gif'), save_all=True, append_images=small[1:], duration=int(1000 / fps), loop=0)


def main(folder):
    rows = list(csv.DictReader(open(os.path.join(folder, 'shots.csv'))))
    for r in rows:
        n, w, h, frames = r['name'], int(r['width']), int(r['height']), int(r['frames'])
        png = os.path.join(folder, n + '.png')
        if frames == 0 and w and os.path.exists(png):
            crop(png, w, h).save(os.path.join(folder, n + '.jpg'), quality=92)
        elif frames > 1:
            clip(folder, n, float(r['fps']))
    print('done', folder)


if __name__ == '__main__':
    main(sys.argv[1])
