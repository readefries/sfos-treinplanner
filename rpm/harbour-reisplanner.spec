Name:       harbour-reisplanner
Summary:    NS trip planner and departure board
Version:    0.1.0
Release:    1
License:    MIT
URL:        https://apiportal.ns.nl/
Source0:    %{name}-%{version}.tar.bz2
Requires:   sailfishsilica-qt5 >= 0.10.9
BuildRequires:  pkgconfig(sailfishapp) >= 1.0.2
BuildRequires:  pkgconfig(Qt5Core)
BuildRequires:  pkgconfig(Qt5Qml)
BuildRequires:  pkgconfig(Qt5Quick)
BuildRequires:  pkgconfig(Qt5Network)
BuildRequires:  desktop-file-utils

%description
Plan train trips in the Netherlands with live NS data: trip advice with
transfers, tracks and delays, departure boards and disruptions.

%prep
%setup -q -n %{name}-%{version}

%build
%qmake5 CONFIG+=sailfish_build
%make_build

%install
%qmake5_install
desktop-file-install --delete-original \
  --dir %{buildroot}%{_datadir}/applications \
  %{buildroot}%{_datadir}/applications/*.desktop

%files
%defattr(-,root,root,-)
%{_bindir}/%{name}
%{_datadir}/%{name}
%{_datadir}/applications/%{name}.desktop
%{_datadir}/icons/hicolor/*/apps/%{name}.png

%changelog
* Tue Dec 08 2026 Hendrik Bruinsma - 0.1.0-1
- Initial release: trip planner, departures, disruptions, cover.
