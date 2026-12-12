"""A stand-in for the removed standard module, on PYTHONPATH only while third_party/uam is configured: its meson.build
checks the mako version through distutils.version, which Python 3.12 dropped. See the Makefile (libuam_nx.a)."""
