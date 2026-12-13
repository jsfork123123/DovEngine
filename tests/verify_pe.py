import pefile,pathlib,sys
base=pathlib.Path(sys.argv[1])
files={f.name.lower():f for f in base.rglob('*') if f.suffix.lower() in ['.dll','.exe']}
dlls={k:pefile.PE(str(f),fast_load=True) for k,f in files.items()}
for name,pe in dlls.items():
 assert pe.FILE_HEADER.Machine==0x8664,name
 pe.max_symbol_exports=100000
 pe.parse_data_directories(directories=[pefile.DIRECTORY_ENTRY['IMAGE_DIRECTORY_ENTRY_IMPORT'],pefile.DIRECTORY_ENTRY['IMAGE_DIRECTORY_ENTRY_EXPORT']])
missing=[]
system=set()
for k,pe in dlls.items():
 print(k, '->', ', '.join(x.dll.decode() for x in pe.DIRECTORY_ENTRY_IMPORT if x.dll.decode().lower() in files))
 for item in pe.DIRECTORY_ENTRY_IMPORT:
  dll=item.dll.decode().lower()
  if dll not in dlls:
   system.add(dll)
   if dll.startswith(('lib','qt','sdl','zlib','vulkan-')):missing.append((k,dll,'Missing DLL'))
   continue
  exports={t.name for t in dlls[dll].DIRECTORY_ENTRY_EXPORT.symbols}
  for sym in item.imports:
   if sym.name and sym.name not in exports:missing.append((k,dll,sym.name))
print('OS imports:',', '.join(sorted(system)))
if missing:print('Unresolved',len(missing),missing[:16]);sys.exit(1)
print('OK. All',len(dlls),'PE files target x64. Bundled named imports resolved.')
