# Builds assets/models/starship.bin, superheavy.bin and tower.bin with Blender 5.3 from the two source projects (see MODEL_ASSETS.md):
#   make_models.ps1 -Blender <blender.exe> -Ship <Starship-V2.blend> -Solids <folder with the .npz and .json of the solids> -Out <folder>
param([string]$Blender,[string]$Ship,[string]$Solids,[string]$Out)
$b=$PSScriptRoot; $null=New-Item -ItemType Directory -Force $Out
function Go($rest){ Start-Process $Blender -ArgumentList $rest -NoNewWindow -PassThru }
$j=@(Go @('-b','--factory-startup','--disable-autoexec',"`"$Ship`"",'-P',"`"$b\ship.py`"",'--',"`"$Out\starship.bin`""))
foreach($w in 'superheavy','tower'){ foreach($l in 0,1,2){ $j+=Go @('-b','--factory-startup','--disable-autoexec','-P',"`"$b\solids.py`"",'--','lod',$w,"$l","`"$Solids`"","`"$Out\${w}_$l.npz`"") } }
$j | % { $_.WaitForExit() }
$j=@(); foreach($w in 'superheavy','tower'){ $j+=Go @('-b','--factory-startup','--disable-autoexec','-P',"`"$b\solids.py`"",'--','write',$w,"`"$Out\${w}_0.npz`"","`"$Out\${w}_1.npz`"","`"$Out\${w}_2.npz`"","`"$Out\$w.bin`"") }
$j | % { $_.WaitForExit() }