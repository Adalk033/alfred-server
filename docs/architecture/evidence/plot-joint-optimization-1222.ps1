param([string]$OutputPath='out/joint-optimization-1222.png')
$ErrorActionPreference='Stop'
if(Test-Path -LiteralPath $OutputPath){throw 'Choose a new figure output path'}
Add-Type -AssemblyName System.Windows.Forms.DataVisualization
Add-Type -AssemblyName System.Drawing
$evidence=Get-Content docs/architecture/evidence/joint-optimization-1222.json -Raw | ConvertFrom-Json
$chart=New-Object System.Windows.Forms.DataVisualization.Charting.Chart
$chart.Width=1500;$chart.Height=900;$chart.BackColor=[Drawing.Color]::White
$chart.Font=New-Object Drawing.Font('Segoe UI',11)
$legend=New-Object System.Windows.Forms.DataVisualization.Charting.Legend 'Goals'
$legend.Docking='Bottom';$legend.Alignment='Center';$chart.Legends.Add($legend)
$title=$chart.Titles.Add('Selección medida de recursos · Server 1.0.19')
$title.Font=New-Object Drawing.Font('Segoe UI',19,[Drawing.FontStyle]::Bold)
$subtitle=$chart.Titles.Add('Contexto 8192 · KV F16 · batch 512 · cinco muestras frías + held-out por candidato')
$subtitle.Font=New-Object Drawing.Font('Segoe UI',12)
$footer=$chart.Titles.Add("Medianas; barras verticales = min–max de decode (5 repeticiones). Escalas independientes; fixtures distintos.`nAuto puede cambiar RAM/VRAM; diferencias no aíslan microbatch. El objetivo prefill de Muse pierde decode.")
$footer.Docking='Bottom';$footer.Font=New-Object Drawing.Font('Segoe UI',11)
$index=0
foreach($name in @('inkling','muse')) {
 $model=$evidence.models.$name
 $area=New-Object System.Windows.Forms.DataVisualization.Charting.ChartArea $name
 $area.Position=New-Object System.Windows.Forms.DataVisualization.Charting.ElementPosition ([single](1+49*$index)),15,48,67
 $area.AxisX.Title='Prefill mediano (tokens/s)';$area.AxisY.Title='Decode mediano (tokens/s)'
 $area.AxisX.IsStartedFromZero=$false;$area.AxisY.IsStartedFromZero=$false
 $area.AxisX.MajorGrid.LineColor=[Drawing.Color]::Gainsboro;$area.AxisY.MajorGrid.LineColor=[Drawing.Color]::Gainsboro
 $area.AxisX.LabelStyle.Format='0';$area.AxisY.LabelStyle.Format='0.0'
 if($name -eq 'inkling'){$area.AxisX.Minimum=800;$area.AxisX.Maximum=1600;$area.AxisY.Minimum=90;$area.AxisY.Maximum=102}
 else{$area.AxisX.Minimum=200;$area.AxisX.Maximum=800;$area.AxisY.Minimum=8;$area.AxisY.Maximum=11.5}
 $area.AxisX.Interval=200;$area.AxisY.Interval=if($name -eq 'inkling'){2}else{.5}
 $chart.ChartAreas.Add($area)
 $modelTitle=$chart.Titles.Add($(if($name -eq 'inkling'){'Inkling · recuperación de documentos'}else{'Muse · salida estructurada'}))
 $modelTitle.DockedToChartArea=$name;$modelTitle.IsDockedInsideChartArea=$false
 $modelTitle.Font=New-Object Drawing.Font('Segoe UI',14,[Drawing.FontStyle]::Bold)
 $ranges=New-Object System.Windows.Forms.DataVisualization.Charting.Series "$name-ranges"
 $ranges.ChartType='ErrorBar';$ranges.ChartArea=$name;$ranges.YValuesPerPoint=3;$ranges.IsVisibleInLegend=$false
 $ranges.MarkerSize=7;$ranges.CustomProperties='ErrorBarStyle=Both'
 $chart.Series.Add($ranges)
 $seriesMap=@{}
 foreach($kind in @('candidate','prompt','memory')) {
  $series=New-Object System.Windows.Forms.DataVisualization.Charting.Series "$name-$kind"
  $series.ChartType='Point';$series.ChartArea=$name;$series.Legend='Goals';$series.IsVisibleInLegend=($index -eq 0)
  $series.SmartLabelStyle.Enabled=$true;$series.SmartLabelStyle.AllowOutsidePlotArea='Partial'
  $series.Font=New-Object Drawing.Font('Segoe UI',10)
  $series.MarkerSize=11;$series.MarkerStyle='Circle';$series.Color=[Drawing.Color]::FromArgb(100,116,139)
  $series.LegendText='Otro candidato'
  if($kind -eq 'prompt'){$series.MarkerStyle='Triangle';$series.MarkerSize=15;$series.Color=[Drawing.Color]::FromArgb(217,119,6);$series.LegendText='Elegido: prefill'}
  if($kind -eq 'memory'){$series.MarkerStyle='Diamond';$series.MarkerSize=14;$series.Color=[Drawing.Color]::FromArgb(5,150,105);$series.LegendText='Elegido: menor memoria'}
  $chart.Series.Add($series);$seriesMap[$kind]=$series
 }
 foreach($record in $model.records) {
  $r=$record.resource_inputs
  $kind='candidate'
  $prompt=$model.prompt_throughput.selected_resources;$memory=$model.low_memory.selected_resources
  if($r.n_ubatch -eq $prompt.n_ubatch -and $r.n_threads -eq $prompt.n_threads -and $r.n_threads_batch -eq $prompt.n_threads_batch){$kind='prompt'}
  if($r.n_ubatch -eq $memory.n_ubatch -and $r.n_threads -eq $memory.n_threads -and $r.n_threads_batch -eq $memory.n_threads_batch){$kind='memory'}
  $s=$seriesMap[$kind]
  $range=[System.Windows.Forms.DataVisualization.Charting.DataPoint]::new([double]$record.prefill_tps_median,[double[]]@($record.decode_tps_median,$record.decode_tps_min,$record.decode_tps_max))
  $range.Color=$s.Color;$ranges.Points.Add($range)
  $point=$s.Points.AddXY([double]$record.prefill_tps_median,[double]$record.decode_tps_median)
  $s.Points[$point].Label="u$($r.n_ubatch) · h$($r.n_threads)/$($r.n_threads_batch)"
 }
 $index++
}
try {$chart.SaveImage($OutputPath,'Png')}
finally {$chart.Dispose()}
