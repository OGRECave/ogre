FROM quay.io/pypa/manylinux_2_28_x86_64:latest
RUN yum install -y libXrandr-devel mesa-libEGL-devel vulkan-devel \
    alsa-lib-devel pulseaudio-libs-devel
WORKDIR /
RUN curl -fLO https://sdk.lunarg.com/sdk/download/1.4.328.1/linux/vulkansdk-linux-x86_64-1.4.328.1.tar.xz && tar xvf vulkansdk-linux-x86_64-1.4.328.1.tar.xz
ENV VULKAN_SDK=/1.4.328.1/x86_64/
WORKDIR /workspace
CMD PATH="/opt/python/$PYVER/bin/:$PATH" pip wheel . --verbose