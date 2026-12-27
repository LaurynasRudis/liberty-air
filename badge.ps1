# Generate original Liberty Air station marks from vector type and signal bars.
Add-Type -AssemblyName System.Drawing
foreach($width in 256,128){
 $height=$width/2
 $bitmap=[Drawing.Bitmap]::new($width,$height)
 $gr=[Drawing.Graphics]::FromImage($bitmap)
 $gr.SmoothingMode='AntiAlias'
 $gr.ScaleTransform($width/256.,$width/256.)
 $navy=[Drawing.SolidBrush]::new([Drawing.Color]::FromArgb(10,21,30))
 $cyan=[Drawing.SolidBrush]::new([Drawing.Color]::FromArgb(57,233,238))
 $ink=if($width -eq 128){[Drawing.Brushes]::White}else{$cyan}
 $gr.TranslateTransform(16,6)
 $mat=[Drawing.Drawing2D.Matrix]::new()
 $mat.Shear(-.14,0);$mat.Translate(12,0)
 $gr.MultiplyTransform($mat)
 $gr.FillRectangle($navy,1,1,224,114)
 $gr.FillRectangle($ink,5,5,216,44)
 function Write-MarkText($word,$brush,$x,$y,$w,$h){
  $path=[Drawing.Drawing2D.GraphicsPath]::new()
  $path.AddString($word,[Drawing.FontFamily]::new('Arial'),1,80,[Drawing.PointF]::new(0,0),[Drawing.StringFormat]::GenericTypographic)
  $bounds=$path.GetBounds()
  $tf=[Drawing.Drawing2D.Matrix]::new()
  $tf.Translate($x,$y);$tf.Scale($w/$bounds.Width,$h/$bounds.Height);$tf.Translate(-$bounds.X,-$bounds.Y)
  $path.Transform($tf);$gr.FillPath($brush,$path);$tf.Dispose();$path.Dispose()
 }
 Write-MarkText 'LIBERTY' $navy 12 11 202 32
 Write-MarkText 'AIR' ([Drawing.Brushes]::White) 11 55 130 53
 $bars=22,38,53,34,19
 for($i=0;$i -lt 5;$i++){$gr.FillRectangle($ink,(151+$i*13),(82-$bars[$i]/2),9,$bars[$i])}
 $gr.Dispose()
 $bitmap.Save("$PSScriptRoot\air$width.png",[Drawing.Imaging.ImageFormat]::Png)
 $stream=[IO.File]::Create("$PSScriptRoot\air$width.raw")
 for($y=0;$y -lt $height;$y++){for($x=0;$x -lt $width;$x++){
  $c=$bitmap.GetPixel($x,$y);$stream.WriteByte($c.R);$stream.WriteByte($c.G);$stream.WriteByte($c.B);$stream.WriteByte($c.A)
 }}
 $stream.Dispose();$bitmap.Dispose()
}
