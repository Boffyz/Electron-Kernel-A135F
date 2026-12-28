# what the hell is this
me try to learn android kernel development :3

Personal fork of [langsdorffkernel A13 (A14 vendor port)](https://github.com/s5e3830-dev/langsdorffkernel-a13), modified to make the exynos850 prosessor to be a fucking nuclear bomb :3

**Features?**
- KazeSU as its root solution
- CPU overclock to 2300 MHz (2.3ghz on a power-saver cpu btw 🥀)
- Single kernel that can be switched both to enforcing and permissive (you can use kernel tune apps like hktweaks to change it or use this command on termux:
  su -c setenforce 0 `for enforcing`
  su -c setenforce 1 `for permissive`

- Boots into the energy-aware governor by default (you can change it though a kernel turning app)

**Can this work on OneUI based roms?**
- idfk 😭

**Known Issues**
- nothing from what i know (other than thermal throlling which is a built-in safety mechanism)

# Installation
> though odin (ap slot)

# is it stable enough?
its a personal fork but your choice ig

# where is kazesu??????
https://github.com/KazeSU/KazeSU

**Credits**
- [Command Weyland / s5e3830-dev](https://github.com/s5e3830-dev/langsdorffkernel-a13) for the original kernel
- [KazeSU](https://github.com/KazeSU/KazeSU) (ui looked cool lmao)
- deepseek (im sorry)
- Claude/Deepseep 🫩

**Device & Notes**
- Device: A135F (Exynos 850)
- Vendor: A145FXXSGDZK1
