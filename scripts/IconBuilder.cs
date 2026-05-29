using System;
using System.Drawing;
using System.Drawing.Imaging;
using System.Drawing.Drawing2D;
using System.Collections.Generic;
using System.Runtime.InteropServices;
using System.IO;

class IconBuilder {
    static void Main(string[] args) {
        if (args.Length < 3) {
            Console.Error.WriteLine("Usage: IconBuilder <src.png> <out.png> <out.ico>");
            Environment.Exit(1);
        }
        string srcPath = args[0], outPng = args[1], outIco = args[2];

        Console.WriteLine("Loading: " + srcPath);
        var src = (Bitmap)Image.FromFile(srcPath);
        var bmp = new Bitmap(src.Width, src.Height, PixelFormat.Format32bppArgb);
        using (var g = Graphics.FromImage(bmp)) {
            g.CompositingMode = CompositingMode.SourceCopy;
            g.DrawImage(src, 0, 0, src.Width, src.Height);
        }
        src.Dispose();
        Console.WriteLine("Size: " + bmp.Width + "x" + bmp.Height);

        FloodClearCorners(bmp, 40);
        Console.WriteLine("Black corners removed");

        string dir = Path.GetDirectoryName(outPng);
        if (!string.IsNullOrEmpty(dir) && !Directory.Exists(dir))
            Directory.CreateDirectory(dir);
        dir = Path.GetDirectoryName(outIco);
        if (!string.IsNullOrEmpty(dir) && !Directory.Exists(dir))
            Directory.CreateDirectory(dir);

        bmp.Save(outPng, ImageFormat.Png);
        Console.WriteLine("Saved PNG: " + outPng);

        BuildIco(bmp, outIco, new int[]{256,128,64,48,32,24,16});
        Console.WriteLine("Saved ICO: " + outIco);
        bmp.Dispose();
    }

    static void FloodClearCorners(Bitmap bmp, int thr) {
        int w = bmp.Width, h = bmp.Height;
        var rect = new Rectangle(0, 0, w, h);
        var data = bmp.LockBits(rect, ImageLockMode.ReadWrite,
                                PixelFormat.Format32bppArgb);
        int stride = data.Stride;
        byte[] buf = new byte[stride * h];
        Marshal.Copy(data.Scan0, buf, 0, buf.Length);

        bool[] visited = new bool[w * h];
        var queue = new Queue<int>();

        int[] cx = {0, w-1, 0, w-1};
        int[] cy = {0, 0, h-1, h-1};
        for (int i = 0; i < 4; i++) {
            int idx = cy[i] * w + cx[i];
            int p = cy[i] * stride + cx[i] * 4;
            int rgb = buf[p] + buf[p+1] + buf[p+2];
            if (rgb <= thr) { queue.Enqueue(idx); visited[idx] = true; }
        }

        int[] dx = {-1, 1, 0, 0};
        int[] dy = {0, 0, -1, 1};
        while (queue.Count > 0) {
            int idx = queue.Dequeue();
            int px = idx % w, py = idx / w;
            int p = py * stride + px * 4;
            buf[p + 3] = 0;
            for (int d = 0; d < 4; d++) {
                int nx = px + dx[d], ny = py + dy[d];
                if (nx < 0 || nx >= w || ny < 0 || ny >= h) continue;
                int ni = ny * w + nx;
                if (visited[ni]) continue;
                int np = ny * stride + nx * 4;
                int nrgb = buf[np] + buf[np+1] + buf[np+2];
                if (nrgb <= thr) { queue.Enqueue(ni); visited[ni] = true; }
            }
        }

        Marshal.Copy(buf, 0, data.Scan0, buf.Length);
        bmp.UnlockBits(data);
    }

    static void BuildIco(Bitmap src, string outPath, int[] sizes) {
        var payloads = new List<byte[]>();
        int side = Math.Max(src.Width, src.Height);
        var square = new Bitmap(side, side, PixelFormat.Format32bppArgb);
        using (var g = Graphics.FromImage(square)) {
            g.Clear(Color.Transparent);
            g.CompositingMode = CompositingMode.SourceCopy;
            g.InterpolationMode = InterpolationMode.HighQualityBicubic;
            int ox = (side - src.Width) / 2, oy = (side - src.Height) / 2;
            g.DrawImage(src, ox, oy, src.Width, src.Height);
        }

        foreach (int sz in sizes) {
            var bmp2 = new Bitmap(sz, sz, PixelFormat.Format32bppArgb);
            using (var g = Graphics.FromImage(bmp2)) {
                g.InterpolationMode = InterpolationMode.HighQualityBicubic;
                g.SmoothingMode = SmoothingMode.HighQuality;
                g.CompositingQuality = CompositingQuality.HighQuality;
                g.DrawImage(square, 0, 0, sz, sz);
            }
            using (var ms = new MemoryStream()) {
                bmp2.Save(ms, ImageFormat.Png);
                payloads.Add(ms.ToArray());
            }
            bmp2.Dispose();
        }
        square.Dispose();

        // Write ICO
        int n = payloads.Count;
        int dirSize = 6 + n * 16;
        using (var fs = new FileStream(outPath, FileMode.Create))
        using (var bw = new BinaryWriter(fs)) {
            bw.Write((ushort)0);
            bw.Write((ushort)1);
            bw.Write((ushort)n);
            int offset = dirSize;
            for (int i = 0; i < n; i++) {
                byte wh = (byte)(sizes[i] >= 256 ? 0 : sizes[i]);
                bw.Write(wh); bw.Write(wh);
                bw.Write((byte)0); bw.Write((byte)0);
                bw.Write((ushort)1); bw.Write((ushort)32);
                bw.Write((uint)payloads[i].Length);
                bw.Write((uint)offset);
                offset += payloads[i].Length;
            }
            for (int i = 0; i < n; i++)
                bw.Write(payloads[i]);
        }
    }
}