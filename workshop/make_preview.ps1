param([string]$OutDir = $PSScriptRoot)
$ErrorActionPreference = 'Stop'
Add-Type -AssemblyName System.Drawing
Add-Type -TypeDefinition @"
using System;
public static class ChessGrain {
    public static void Fill(byte[] pixels, int stride, int size) {
        Random random = new Random(23);
        for (int y=0;y<size;y++) for (int x=0;x<size;x++) {
            double a=(x-512)/700.0, b=(y-425)/690.0;
            double v=Math.Max(0,1-Math.Sqrt(a*a+b*b));
            double g=random.NextDouble()*4-2;
            int i=y*stride+x*4;
            pixels[i]=(byte)(11+23*v+g);
            pixels[i+1]=(byte)(13+35*v+g);
            pixels[i+2]=(byte)(10+29*v+g);
            pixels[i+3]=255;
        }
    }
}
"@
function Ink($r,$g,$b,$a=255) { [Drawing.Color]::FromArgb($a,$r,$g,$b) }
function Brush($color) { [Drawing.SolidBrush]::new($color) }
function Font($family,$size) { [Drawing.Font]::new($family,$size,[Drawing.FontStyle]::Bold,[Drawing.GraphicsUnit]::Pixel) }
$sheet=[Drawing.Bitmap]::new(1024,1024,[Drawing.Imaging.PixelFormat]::Format32bppArgb)
$rect=[Drawing.Rectangle]::new(0,0,1024,1024)
$bits=$sheet.LockBits($rect,[Drawing.Imaging.ImageLockMode]::WriteOnly,$sheet.PixelFormat)
$bytes=[byte[]]::new($bits.Stride*1024)
[ChessGrain]::Fill($bytes,$bits.Stride,1024)
[Runtime.InteropServices.Marshal]::Copy($bytes,0,$bits.Scan0,$bytes.Length)
$sheet.UnlockBits($bits)
$canvas=[Drawing.Graphics]::FromImage($sheet)
$canvas.SmoothingMode='AntiAlias'
$canvas.TextRenderingHint='AntiAliasGridFit'
$mono=Font 'Consolas' 19
$seed=[Random]::new(17)
$log=@('DEPLOY | folding board set down','JOIN | white takes seat','JOIN | black takes seat','MOVE | e2-e4','MOVE | c7-c5','MOVE | g1-f3','MOVE | d7-d6','CHECK | king under attack','CASTLE | O-O','FOLD | set returned to case')
for($y=15;$y -lt 1024;$y+=30) {
    $id=$seed.Next($log.Count)
    $line='[{0:00}:{1:00}:{2:00}] {3}' -f $seed.Next(24),$seed.Next(60),$seed.Next(60),$log[$id]
    $ink=Brush (Ink 133 165 116 34)
    if($id -eq 7) {$ink.Dispose(); $ink=Brush (Ink 190 60 50 46)}
    $canvas.DrawString($line,$mono,$ink,18,$y)
    $ink.Dispose()
}
$accent=Ink 225 190 109
$wash=Brush (Ink 225 190 109 30)
$gold=Brush $accent
$emblem=[Drawing.Drawing2D.GraphicsPath]::new()
$emblem.StartFigure()
$emblem.AddBezier(351,498,359,449,389,408,444,377)
$emblem.AddBezier(444,377,480,358,510,335,526,302)
$emblem.AddBezier(526,302,490,332,464,308,439,334)
$emblem.AddBezier(439,334,409,375,379,357,359,333)
$emblem.AddBezier(359,333,341,313,350,301,371,275)
$emblem.AddBezier(371,275,402,238,440,203,483,182)
$emblem.AddLines([Drawing.Point[]]@([Drawing.Point]::new(483,182),[Drawing.Point]::new(494,131),[Drawing.Point]::new(535,169),[Drawing.Point]::new(570,144),[Drawing.Point]::new(581,190)))
$emblem.AddBezier(581,190,665,215,693,301,675,384)
$emblem.AddBezier(675,384,666,429,681,459,705,498)
$emblem.CloseFigure()
for($w=37;$w -ge 18;$w-=6) {
    $glow=[Drawing.Pen]::new((Ink 225 190 109 10),$w)
    $glow.LineJoin='Round'
    $canvas.DrawPath($glow,$emblem)
    $glow.Dispose()
}
$outline=[Drawing.Pen]::new($accent,12)
$outline.LineJoin='Round'
$canvas.FillPath($wash,$emblem)
$canvas.DrawPath($outline,$emblem)
$canvas.FillEllipse($gold,442,247,18,18)
$canvas.DrawLine($outline,468,210,505,191)
$canvas.DrawRectangle($outline,322,507,411,48)
for($i=0;$i -lt 8;$i+=2) {$canvas.FillRectangle($gold,330+$i*50,513,50,36)}
$canvas.DrawLine($outline,306,579,748,579)
$center=[Drawing.StringFormat]::new()
$center.Alignment='Center'
$title=Font 'Arial Black' 164
$sub=Font 'Arial' 40
$paper=Brush (Ink 236 232 220)
$shadow=Brush (Ink 0 0 0 165)
$canvas.DrawString('CHESS',$title,$shadow,518,646,$center)
$canvas.DrawString('CHESS',$title,$paper,512,638,$center)
$canvas.DrawString('PLACE  ·  PLAY  ·  FOLD',$sub,$gold,512,838,$center)
$canvas.TranslateTransform(104,866)
$canvas.RotateTransform(45)
$red=Brush (Ink 214 38 32)
$border=[Drawing.Pen]::new((Ink 34 15 13),3)
$canvas.FillRectangle($shadow,-270,-52,615,108)
$canvas.FillRectangle($red,-270,-50,600,94)
$canvas.DrawLine($border,-270,-44,330,-44)
$canvas.DrawLine($border,-270,38,330,38)
$ribbonFont=Font 'Consolas' 42
$canvas.DrawString('ZloyDed.dll',$ribbonFont,$paper,52,-29,$center)
$canvas.ResetTransform()
$canvas.Dispose()
$jpg=[Drawing.Imaging.ImageCodecInfo]::GetImageEncoders() | Where-Object MimeType -eq 'image/jpeg'
$codec=[Drawing.Imaging.EncoderParameters]::new(1)
$codec.Param[0]=[Drawing.Imaging.EncoderParameter]::new([Drawing.Imaging.Encoder]::Quality,[long]92)
$sheet.Save((Join-Path $OutDir 'preview.jpg'),$jpg,$codec)
$small=[Drawing.Bitmap]::new(512,512)
$render=[Drawing.Graphics]::FromImage($small)
$render.InterpolationMode='HighQualityBicubic'
$render.DrawImage($sheet,0,0,512,512)
$render.Dispose()
$small.Save((Join-Path $OutDir 'preview_512.jpg'),$jpg,$codec)
$small.Dispose()
$sheet.Dispose()
