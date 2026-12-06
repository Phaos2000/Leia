# User-authorized rollback of only Leia's Hyper-V experiment. No automatic reboot.
$ErrorActionPreference='Stop'
$repo=(Resolve-Path (Join-Path $PSScriptRoot '..\..\..')).Path
$root=Join-Path $repo 'local-test\leia-hyperv'
$run=Join-Path $root 'guest-20261202-194744'
$iso=Join-Path $root 'media\Win10-Enterprise-Eval-22H2-x64-en-us.iso'
$vhd=Join-Path $run 'Windows10.vhdx'
$name='Leia-Win10-19045-Test'
$entry=Join-Path $PSScriptRoot 'run_guest_provision.ps1'
$log=Join-Path $repo ('local-test\leia-hyperv-rollback-{0:yyyyMMdd-HHmmss}.txt' -f (Get-Date))
Start-Transcript -Path $log
try{
    $admin=([Security.Principal.WindowsPrincipal][Security.Principal.WindowsIdentity]::GetCurrent()).IsInRole([Security.Principal.WindowsBuiltInRole]::Administrator)
    if(!$admin){throw 'Administrator required'}
    # Cancel only the identified Leia provisioning process (never a generic DISM or other process).
    $procs=@(Get-CimInstance Win32_Process | Where-Object {$_.Name -eq 'powershell.exe' -and $_.CommandLine -and $_.CommandLine.Contains($entry)})
    foreach($proc in $procs){ "STOP Leia provision process $($proc.ProcessId)"; Stop-Process -Id $proc.ProcessId -Force; Wait-Process -Id $proc.ProcessId -Timeout 15 -ErrorAction SilentlyContinue }
    Import-Module Hyper-V
    if((Get-Service vmms).Status -ne 'Running'){Start-Service vmms}
    $vms=@(Get-VM)
    $owned=@($vms | Where-Object Name -eq $name)
    if($owned.Count -gt 1){throw 'Unexpected duplicate VM'}
    if($owned.Count -eq 1){
        $disks=@(Get-VMHardDiskDrive -VM $owned[0])
        if($disks.Count -ne 1 -or !([IO.Path]::GetFullPath($disks[0].Path).StartsWith($run+'\',[StringComparison]::OrdinalIgnoreCase))){throw 'Refusing VM removal: disk identity differs'}
        if($owned[0].State -ne 'Off'){Stop-VM -VM $owned[0] -TurnOff -Force}
        Remove-VM -VM $owned[0] -Force
        'Owned Leia VM removed'
    }
    if(Test-Path -LiteralPath $vhd){
        $mounted=Get-VHD -Path $vhd
        if($mounted.Attached){
            $ok=$false
            for($i=0;$i -lt 12;$i++){try{Dismount-VHD -Path $vhd -ErrorAction Stop;$ok=$true;break}catch{Start-Sleep 5}}
            if(!$ok){throw 'Leia virtual disk still in use; refusing deletion'}
        }
        if((Get-VHD -Path $vhd).Attached){throw 'Leia virtual disk still attached'}
        'Owned Leia VHD detached'
    }
    if(Test-Path -LiteralPath $iso){
        if((Get-DiskImage -ImagePath $iso).Attached){Dismount-DiskImage -ImagePath $iso | Out-Null}
        if((Get-DiskImage -ImagePath $iso).Attached){throw 'Leia ISO still attached'}
        'Owned Leia ISO detached'
    }
    # Preserve previous logs and project source. Delete only known, disposable project-local guest/media directories.
    foreach($dir in @($run,(Join-Path $root 'media'),(Join-Path $root 'guest-payload'))){
        if(Test-Path -LiteralPath $dir){
            $item=Get-Item -LiteralPath $dir
            if(!$item.PSIsContainer -or ($item.Attributes -band [IO.FileAttributes]::ReparsePoint) -or !($item.FullName.StartsWith($root+'\',[StringComparison]::OrdinalIgnoreCase))){throw "Refusing unexpected path $dir"}
            Remove-Item -LiteralPath $dir -Recurse -Force
            "Removed $dir"
        }
    }
    if(Get-VM -Name $name -ErrorAction SilentlyContinue){throw 'Leia VM still registered'}
    $others=@(Get-VM)
    if($others.Count){$others|Format-Table Name,State;throw 'Other VMs exist; not disabling Hyper-V until separately authorized'}
    $before=Get-WindowsOptionalFeature -Online -FeatureName Microsoft-Hyper-V-All
    "BEFORE rollback Hyper-V: $($before.State)"
    if($before.State -eq 'Enabled'){
        Disable-WindowsOptionalFeature -Online -FeatureName Microsoft-Hyper-V-All -NoRestart | Format-List
    }elseif($before.State -notin @('Disabled','DisablePending')){throw "Unexpected feature state $($before.State)"}
    Get-WindowsOptionalFeature -Online | Where-Object FeatureName -like 'Microsoft-Hyper-V*' | Format-Table FeatureName,State
    Get-CimInstance Win32_ComputerSystem | Select HypervisorPresent | Format-List
    'ROLLBACK COMPLETE; no host restart triggered. Hypervisor status can remain active until manual restart.'
}finally{Stop-Transcript}
