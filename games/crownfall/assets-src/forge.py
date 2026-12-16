"""Generate the soft particle light, run from the game directory."""
from PIL import Image
import numpy as np
y,x=np.ogrid[-128:128,-128:128]
alpha=np.maximum(0,1-np.sqrt(x*x+y*y)/128)**2
im=Image.new('RGBA',(256,256),'white')
im.putalpha(Image.fromarray((alpha*255).astype('uint8')))
im.save('assets/glow.png')
