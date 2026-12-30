param([string]$Folder)
$ErrorActionPreference='Stop'
Add-Type -AssemblyName System.Drawing
$chin=Get-Item -LiteralPath (Join-Path $Folder 'exolab_chin-gun_reticle.png')
$files=Get-ChildItem -LiteralPath $Folder -Filter *.png | Where-Object Name -ne $chin.Name | Sort-Object Name
if($files.Count -ne 20){throw 'Expected 20 reticles'}
$sheet=[Drawing.Bitmap]::new(512,512)
$g=[Drawing.Graphics]::FromImage($sheet)
$g.InterpolationMode='HighQualityBicubic'
$g.PixelOffsetMode='HighQuality'
for($i=0;$i -lt 64;$i++){
 $k=if($i -lt 20){$i}elseif($i -lt 44){10}elseif($i -lt 54){17}else{16}
 # Tile 20 duplicated the static laser in tile 10.
 $source=if($i -eq 20){$chin}else{$files[$k]}
 $b=[Drawing.Bitmap]::new($source.FullName)
 if($b.Width -ne 144 -or $b.Height -ne 144){throw 'Bad reticle dimensions'}
 $g.ResetTransform()
 $g.TranslateTransform(($i%8*64+32),([math]::Floor($i/8)*64+32))
 if($i -ge 20 -and $i -lt 44){$g.RotateTransform(($i-20)*5)}
 if($i -ge 44){
  $dx=[int](($i%10+6)%10 * 1.25)
  if($i -lt 54){
   $g.ScaleTransform((64/144),(64/144))
   foreach($x in 0,52,92){
    $w=if($x -eq 52){40}else{52}
    $offset=if($x -eq 0){$dx}elseif($x -eq 92){-$dx}else{0}
    $g.DrawImage($b,[Drawing.Rectangle]::new(($x-72+$offset),-72,$w,144),$x,0,$w,144,[Drawing.GraphicsUnit]::Pixel) 
   }
  }else{
   $g.DrawImage($b,(-32+$dx),(-32+$dx),(64-2*$dx),(64-2*$dx))
  }
 }else{$g.DrawImage($b,-32,-32,64,64)}
 $b.Dispose()
}
$g.Dispose()
$sheet.Save("$env:TEMP\exo248check.png",[Drawing.Imaging.ImageFormat]::Png)
$lock=$sheet.LockBits([Drawing.Rectangle]::new(0,0,512,512),'ReadOnly','Format32bppArgb')
$bytes=[byte[]]::new(512*512*4)
[Runtime.InteropServices.Marshal]::Copy($lock.Scan0,$bytes,0,$bytes.Length)
$sheet.UnlockBits($lock)
$sheet.Dispose()
for($i=0;$i -lt $bytes.Length;$i+=4){$v=$bytes[$i];$bytes[$i]=$bytes[$i+2];$bytes[$i+2]=$v}
[IO.Directory]::CreateDirectory("$PSScriptRoot\..\images")|Out-Null
[IO.File]::WriteAllBytes("$PSScriptRoot\..\images\exolab_reticles.rgba",$bytes)
