# what the hell is this
Personal fork of [langsdorffkernel A13 kernel](https://github.com/s5e3830-dev/langsdorffkernel-a13), modified to make the **Exynos850** prosessor to be *a fucking nuclear bomb :3* (or just me try to learn android kernel development :3)

# Features?
- **KazeSU** as *its root solution*
- CPU overclock to **2300 MHz** (2.3ghz on *a power-saver cpu* btw 🥀)
- Single kernel that can be switched both **enforcing** and **permissive** (you can use kernel-tuning apps like hktweaks to change it or use this command on termux:
<p align="center">
	<ins>for permissive</ins>
  
	 su -c setenforce 0

<p align="center">
	<ins>for enforcing</ins>
  
    su -c setenforce 1

- Boots into the **energy-aware governor** by default (you can change it though a kernel-turning app)

# Can this work on OneUI based roms?
- *idfk 😭*

# Known Issues
- nothing from what i know (other than **thermal throlling** which is a built-in safety mechanism)

# Installation
though **odin** (ap slot)

# is it stable enough?
its a **personal fork** but your choice ig

# Credits
- [Command Weyland / s5e3830-dev](https://github.com/s5e3830-dev/langsdorffkernel-a13) for the original kernel
- [KazeSU](https://github.com/KazeSU/KazeSU)
- deepseek (im sorry)
