from pathlib import Path
files=sorted(Path('data').glob('lab*.m'))
assert len(files)==10
out=['#pragma once','struct BuiltinLab {const char* name; const char* source;};','static const BuiltinLab LABS[] = {']
for f in files:
 out.append('{"'+f.name+'", R"MATLAB('+f.read_text()+')MATLAB"},')
out+=['};','static constexpr int LAB_COUNT=10;','static const BuiltinLab HELPERS[] = {']
for f in sorted(Path('data').glob('*.m')):
 if not f.name.startswith('lab'):
  out.append('{\"'+f.name+'\", R\"MATLAB('+f.read_text()+')MATLAB\"},')
out+=['};']
Path('include/BuiltinLabs.h').write_text('\n'.join(out)+'\n')
