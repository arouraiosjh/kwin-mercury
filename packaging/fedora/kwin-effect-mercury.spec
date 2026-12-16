%global debug_package %{nil}

Name:           kwin-effect-mercury
Version:        4.0.0
Release:        1%{?dist}
Summary:        Liquid metal minimize effect for KWin

License:        GPL-2.0-or-later
URL:            https://github.com/arouraiosjh/kwin-mercury
Source0:        %{url}/archive/refs/tags/v%{version}/kwin-mercury-%{version}.tar.gz

BuildRequires:  cmake
BuildRequires:  gcc-c++
BuildRequires:  extra-cmake-modules
BuildRequires:  qt6-qtbase-devel
BuildRequires:  kf6-kcoreaddons-devel
BuildRequires:  kf6-kconfig-devel
BuildRequires:  kwin-devel
Requires:       kwin

%description
A KWin 6 effect that animates a window on minimize: the window sags, melts into
a bead of liquid metal and drops into its task manager icon, then plays back in
reverse on restore.

%prep
%autosetup -n kwin-mercury-%{version}

%build
%cmake -DCMAKE_BUILD_TYPE=Release
%cmake_build

%install
%cmake_install

%files
%license LICENSE
%{_kf6_plugindir}/kwin/effects/plugins/mercury.so

%changelog
* Mon Dec 15 2026 Giannis <arouraiosjh@users.noreply.github.com> - 4.0.0-1
- Initial packaging
