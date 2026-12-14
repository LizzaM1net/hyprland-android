# Builder only. The rootfs is pacstrap'd into a mounted directory, not into this image.
# archlinux:latest is amd64. build.sh passes --platform linux/amd64 so Apple Silicon
# Docker emulates it. Pacman's own syscall sandbox returns EINVAL under that emulation.
FROM archlinux:latest

# The image already sets DisableSandboxFilesystem. Syscall sandboxing still
# fails under emulation (seccomp EINVAL), and that is what blocks the download.
RUN sed -i 's/^#DisableSandboxSyscalls/DisableSandboxSyscalls/' /etc/pacman.conf \
 && pacman -Syu --noconfirm \
 && pacman -S --noconfirm arch-install-scripts curl \
 && mkdir -p /usr/share/pacman/keyrings \
 && curl -fsSL -o /usr/share/pacman/keyrings/archlinuxarm.gpg \
      https://raw.githubusercontent.com/archlinuxarm/archlinuxarm-keyring/master/archlinuxarm.gpg \
 && curl -fsSL -o /usr/share/pacman/keyrings/archlinuxarm-trusted \
      https://raw.githubusercontent.com/archlinuxarm/archlinuxarm-keyring/master/archlinuxarm-trusted \
 && curl -fsSL -o /usr/share/pacman/keyrings/archlinuxarm-revoked \
      https://raw.githubusercontent.com/archlinuxarm/archlinuxarm-keyring/master/archlinuxarm-revoked \
 && pacman-key --init \
 && pacman-key --populate archlinuxarm \
 && gpg --homedir /etc/pacman.d/gnupg --batch --yes --lsign-key 68B3537F39A313B3E574D06777193F152BDBE6A6
