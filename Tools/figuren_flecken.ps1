# Flecken auf den Figuren: Die Farbbilder haben schwarze Zwischenraeume, die aus der Ferne an den
# Naehten als dunkle Flecken durchscheinen. Dieses Skript zieht die Farbe vom Rand in die Zwischenraeume.
# Reihenfolge: figuren_flecken.py in Unreal (holt die Bilder), dieses Skript, figuren_flecken.py nochmal (baut sie ein).
param([string]$Ordner = "C:\Unreal\SmallTownBoss\Saved\FigurTexturen")
Add-Type -ReferencedAssemblies System.Drawing -TypeDefinition @'
using System.Drawing;
using System.Drawing.Imaging;
using System.Runtime.InteropServices;
public static class Flecken
{
    public static int Fuellen(System.IO.Stream input, string path)
    {
        using (var src = new Bitmap(input))
        using (var bmp = src.Clone(new Rectangle(0, 0, src.Width, src.Height), PixelFormat.Format32bppArgb))
        {
            int w = bmp.Width, h = bmp.Height;
            var data = bmp.LockBits(new Rectangle(0, 0, w, h), ImageLockMode.ReadWrite, PixelFormat.Format32bppArgb);
            var p = new int[w * h];
            Marshal.Copy(data.Scan0, p, 0, p.Length);
            var voll = new bool[w * h];
            var queue = new int[w * h];
            int head = 0, tail = 0, leer = 0;
            for (int i = 0; i < p.Length; i++)
            {
                int c = p[i];
                voll[i] = ((c >> 16) & 255) > 3 || ((c >> 8) & 255) > 3 || (c & 255) > 3;
                if (voll[i]) queue[tail++] = i; else leer++;
            }
            int[] dx = { 1, -1, 0, 0 }, dy = { 0, 0, 1, -1 };
            while (head < tail)
            {
                int i = queue[head++], x = i % w, y = i / w;
                for (int k = 0; k < 4; k++)
                {
                    int nx = x + dx[k], ny = y + dy[k];
                    if (nx < 0 || ny < 0 || nx >= w || ny >= h) continue;
                    int n = ny * w + nx;
                    if (voll[n]) continue;
                    voll[n] = true; p[n] = p[i]; queue[tail++] = n;
                }
            }
            Marshal.Copy(p, 0, data.Scan0, p.Length);
            bmp.UnlockBits(data);
            bmp.Save(path, ImageFormat.Png);
            return leer * 100 / p.Length;
        }
    }
}
'@
foreach ($png in Get-ChildItem "$Ordner\roh" -Filter *.png) {
    $ms = New-Object IO.MemoryStream(, [IO.File]::ReadAllBytes($png.FullName))
    $anteil = [Flecken]::Fuellen($ms, (Join-Path $Ordner $png.Name))
    "$($png.BaseName): $anteil% Zwischenraum gefuellt"
}