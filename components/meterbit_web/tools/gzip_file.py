"""Compress one file for the web server. Usage: gzip_file.py SOURCE DESTINATION"""
import gzip
import sys

with open(sys.argv[1], "rb") as source:
    data = gzip.compress(source.read(), 9, mtime=0)
with open(sys.argv[2], "wb") as destination:
    destination.write(data)
