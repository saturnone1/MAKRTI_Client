FROM mcr.microsoft.com/dotnet/sdk:10.0 AS dotnet

FROM rockylinux:9

RUN dnf -y install \
      cmake gcc gcc-c++ git make python3 tar gzip findutils \
      libicu openssl-libs zlib \
    && dnf clean all

COPY --from=dotnet /usr/share/dotnet /usr/share/dotnet
RUN ln -s /usr/share/dotnet/dotnet /usr/bin/dotnet

ENV DOTNET_CLI_TELEMETRY_OPTOUT=1 \
    DOTNET_NOLOGO=1
WORKDIR /workspace
