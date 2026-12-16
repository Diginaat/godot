# Runtime regression gate: compile all ten OSC-GI variants and exercise both caches.
param([ValidateRange(120, 10000)][int]$Frames = 180)
$ErrorActionPreference = "Stop"
. "$PSScriptRoot\..\common.ps1"
$Godot = Get-Editor
$Results = Join-Path $Out "osc-gi-shaders"
New-Item -ItemType Directory -Force $Results | Out-Null
$Cases = @(
	@{ Name = "surface"; Settings = "quality:4,custom_gi_distance:100.0" },
	@{ Name = "grid"; Settings = "quality:4,custom_gi_distance:1.0" },
	@{ Name = "blend"; Settings = "quality:4,custom_gi_distance:10.0" },
	@{ Name = "no-fallback"; Settings = "quality:4,custom_gi_distance:10.0,world_space_fallback:0" },
	@{ Name = "no-reflections"; Settings = "glossy_reflections:0,sharp_reflections:0" },
	@{ Name = "direct"; Settings = "debug_view:3" },
	@{ Name = "single-bounce"; Settings = "quality:4,debug_view:4,custom_gi_distance:1.0" }
)
Push-Location $RepoRoot
try {
	foreach ($Case in $Cases) {
		$Log = Join-Path $Results "$($Case.Name).log"
		$Shot = Join-Path $Results "$($Case.Name).png"
		& $Godot --verbose --gpu-validation --rendering-driver vulkan --path misc/ddgi_test_project -- `
			--view=room --gi=none --osc=1 --anim=0 --res=640x360 "--frames=$Frames" `
			"--osc_set=$($Case.Settings)" "--shot=$Shot" > $Log 2>&1
		if ($LASTEXITCODE -ne 0) { throw "$($Case.Name): engine failed; see $Log" }
		$Text = Get-Content -Raw $Log
		if ($Text -match "(?m)^ERROR:|Validation Error|VUID-") {
			throw "$($Case.Name): runtime error; see $Log"
		}
		if ($Text -notmatch "OSC-GI: cache of" -or $Text -notmatch "Screenshot .*: OK") {
			throw "$($Case.Name): OSC-GI inactive or screenshot missing; see $Log"
		}
		$Variants = "SHADER_VARIANTS: OscGiCacheShaderRD " + ((0..9 | ForEach-Object { "$_=1/1" }) -join " ")
		if (-not $Text.Contains($Variants)) { throw "$($Case.Name): not all variants compiled; see $Log" }
		if ($Case.Name -eq "grid" -and $Text -notmatch "OSC-GI cache: 0 of .*world grid [1-9][0-9]* updates") {
			throw "Grid-only case did not exercise the world grid; see $Log"
		}
		if ($Case.Name -eq "no-fallback" -and $Text -notmatch "OSC-GI cache: [1-9][0-9]* of .*world grid 0 updates") {
			throw "Fallback-off case did not exercise the surface cache alone; see $Log"
		}
		Write-Host "$($Case.Name): PASS"
	}
} finally {
	Pop-Location
}
Write-Host "Screenshots and logs: $Results"
