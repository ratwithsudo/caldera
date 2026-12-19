Name:           caldera
Version:        %{caldera_version}
Release:        1%{?dist}
Summary:        DualSense game launcher
License:        LicenseRef-Caldera
URL:            https://github.com/ratwithsudo/caldera
Source0:        %{name}-%{version}.tar.gz

BuildRequires:  cmake
BuildRequires:  ninja-build
BuildRequires:  gcc-c++
BuildRequires:  qt6-qtbase-devel
BuildRequires:  qt6-qtdeclarative-devel
BuildRequires:  sdl2-compat-devel
BuildRequires:  sqlite-devel
BuildRequires:  pkgconf-pkg-config

Requires:       qt6-qtbase
Requires:       qt6-qtdeclarative
Requires:       sdl2-compat
Requires:       sqlite-libs

%description
Caldera is a DualSense game launcher.

%prep
%autosetup

%build
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX=%{_prefix} -DCALDERA_VERSION=%{version}
cmake --build build

%install
DESTDIR=%{buildroot} cmake --install build

%files
%{_bindir}/caldera
%{_datadir}/applications/caldera.desktop
