![Alt text](banner/banner.jpg?raw=true "Logo")
<div align="center">

[Electron Custom kernel](https://boffy.neocities.org/ElectronKernel) for the Samsung Galaxy A13 (Exynos850)
</div>
	
# what the hell is this
Personal fork of [langsdorffkernel A13 kernel](https://github.com/s5e3830-dev/langsdorffkernel-a13), modified to make the **Exynos850** prosessor to be *a fucking nuclear bomb* (or just me try to learn android kernel development :3)

<details>
  <summary><h1>Features?</h1></summary>
	
- **KazeSU** as *its root solution*
- CPU overclocked to **2210MHz (2.21 GHz)** with an experimental **2300MHz (2.3 GHz)** top step exposed in cpufreq
- GPU overclocked to **1196 MHz (1.1GHz)**
- Support for [Droidspaces](https://www.droidspaces.org/)
- Single kernel that can be switched both **enforcing** and **permissive**, you can use kernel-tuning apps like hktweaks to change it and use this command on termux:
<div align="center">
	<ins>for permissive</ins>
  
	 su -c setenforce 0
</div>

<div align="center">
	<ins>for enforcing</ins>
  
    su -c setenforce 1
</div>

- Boots into the **energy-aware governor** by default (you can change it though a kernel-tuning app)

  </details>

# Geekbench benchmark results

`2.0ghz`
<div>
<img src="Geekbench/Screenshot_20261230-123411_Geekbench 7.png" width="250">
</div>

`2.3ghz`
<div>
<img src="Geekbench/Screenshot_20261230-130059_Geekbench 7.png" width="250">
</div>
<p>(model is A145F because of a custom vendor)</p>


> [!CAUTION]
> **I'm not responsible for bricked devices, random bootloops, or your A13 Exynos refusing to boot.**
>
> **You're** the one who's deciding to flash this kernel

> [!NOTE]
> if you really want to flash this kernel, make sure to backup your boot and dtbo images though a custom recovery like twrp (as it modifies both files)

> [!IMPORTANT]
> you might need [this vendor and odm](https://github.com/s5e3830-dev/langsdorffkernel-a13/releases) images for this kernel to boot

# Can this work on OneUI based roms?
- *[try it and see](https://tryitands.ee/)*

# Known Issues
- opening the camera makes a **"marble/clicking"** sound effect and **thermal throlling**

# Installation
though **odin** (ap slot)

# is it stable enough?
its a **personal fork** but your choice ig

# Credits
- [Command Weyland / s5e3830-dev](https://github.com/s5e3830-dev/langsdorffkernel-a13) for the original kernel
- [KazeSU](https://github.com/KazeSU/KazeSU)
- deepseek (im sorry)
- [Droidspaces](https://github.com/ravindu644/droidspaces-oss)
