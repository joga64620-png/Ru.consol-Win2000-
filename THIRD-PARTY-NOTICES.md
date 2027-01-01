THIRD-PARTY NOTICES
===================

This project (ru.consol / Ru consol / Bobr Studio Code) uses or bundles
the following third-party components:

1. Python 3.2.5
---------------
Copyright (c) 2001-2012 Python Software Foundation. All Rights Reserved.
License: Python Software Foundation License (PSF).
The full license text is available at:
https://docs.python.org/3.2/license.html

Python is used as a bundled interpreter (libs/pyton/python.exe or
libs/python/python.exe) and optionally via system Python from PATH
(command: run script.py --path).

2. TDM-GCC 4.8.1-3 (GCC / MinGW-w64 toolchain)
----------------------------------------------
Copyright (C) 1988-2013 Free Software Foundation, Inc.
License: GNU General Public License v3.0 (GPLv3), with the GCC Runtime
Library Exception.

GCC is used to compile C/C++ sources and resources (gcc, g++, windres).
Runtime libraries (libgcc, libstdc++) are linked statically into the
produced executables under the GCC Runtime Library Exception.

Full GPLv3 text:
https://www.gnu.org/licenses/gpl-3.0.html

GCC Runtime Library Exception:
https://www.gnu.org/licenses/gcc-exception-3.1.html

3. Windres / binutils
---------------------
Part of the GCC/MinGW toolchain, distributed under GPLv3.
Used for compiling Windows resource files (res.rc -> res.o).

4. Windows API / Win32
----------------------
The program uses standard Windows API (Win32, GDI, Shell, Comdlg32).
No Microsoft runtime is bundled beyond what is required by the target
Windows version.
