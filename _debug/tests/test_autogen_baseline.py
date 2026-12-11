"""Keep companion evolution from 9671a48. Phrase length lives in the music header."""
from pathlib import Path
import subprocess
root=Path(__file__).resolve().parents[2]
p='platformio/toern_generate.ino'
current=(root/p).read_text()+(root/'platformio/apps/agen/agen_engine.ino.h').read_text();baseline=subprocess.check_output(['git','show','9671a48:platformio/toern_helpers.ino'],cwd=root,text=True)
def function(text,name):
 start=text.index(name+'(');start=text.rfind('\n',0,start)+1
 # Skip a forward declaration where applicable.
 while text.find(';',start)<text.find('{',start):
  start=text.index(name+'(',text.index(';',start)+1);start=text.rfind('\n',0,start)+1
 end=text.index('{',start)+1;depth=1
 while depth:
  depth+=(text[end]=='{')-(text[end]=='}');end+=1
 return text[start:end].replace('FLASHMEM static ', 'FLASHMEM ').replace('appPatternWidth()', 'maxX').replace('APP_PATTERN_ROWS', 'maxY')
for name in ['evolveCompanionChannelFromBase','generateCompanionChannelPage']:
 assert function(current,name)==function(baseline,name),name+' changed from the requested musical policy'
# Assignments now route probabilities by musical role; the probability policy stays intact.
probabilities=function(current,'applyAutogenProbabilities').replace('noteChance(autogenRoleChannel(channel),','noteChance(channel,')
assert probabilities==function(baseline,'applyAutogenProbabilities')
print('PASS: evolution, companion generation and default-role probability match 9671a48; the 64-bar phrase form is covered by test_autogen_visual_music.py.')
