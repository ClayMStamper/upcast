# Upcast logo: a portrait screen (mint frame) with an arrow rising out of its top.
# Drawn as pixel art on a 16 and a 32 grid, then scaled by whole numbers only.
from PIL import Image, ImageDraw
BG=(17,18,20,255); EDGE=(42,44,48,255); MINT=(94,232,210,255); MINT_D=(52,150,136,255)
WHITE=(240,241,243,255); SCREEN=(10,11,12,255); CLEAR=(0,0,0,0)

def tile(n, r):
    im=Image.new('RGBA',(n,n),CLEAR); d=ImageDraw.Draw(im)
    d.rounded_rectangle((0,0,n-1,n-1),radius=r,fill=EDGE)
    d.rounded_rectangle((1,1,n-2,n-2),radius=max(0,r-1),fill=BG)
    return im,d

def grid32():
    im,d=tile(32,7)
    d.rectangle((6,12,25,29),fill=MINT)             # wide screen: fills most of the tile
    d.rectangle((9,15,22,26),fill=SCREEN)           # 3 px frame
    d.rectangle((6,27,25,29),fill=MINT_D)           # chin, a touch darker
    d.rectangle((13,8,18,25),fill=WHITE)            # bold 6 px shaft, through the top edge
    for i in range(8):                              # big head, above the screen
        d.rectangle((15-i-1,2+i,16+i+1,2+i),fill=WHITE) if i else d.rectangle((14,2,17,2),fill=WHITE)
    return im

def grid16():
    im,d=tile(16,3)
    d.rectangle((2,6,13,14),fill=MINT)
    d.rectangle((4,8,11,12),fill=SCREEN)
    d.rectangle((2,13,13,14),fill=MINT_D)
    d.rectangle((6,4,9,12),fill=WHITE)
    for i in range(4):
        d.rectangle((7-i-(1 if i else 0),1+i,8+i+(1 if i else 0),1+i),fill=WHITE)
    return im

g16,g32=grid16(),grid32()
sizes={16:g16,32:g32,48:g16.resize((48,48),Image.NEAREST),64:g32.resize((64,64),Image.NEAREST),
       128:g32.resize((128,128),Image.NEAREST),256:g32.resize((256,256),Image.NEAREST)}
for n,im in sizes.items(): im.save(f'upcast-{n}.png')
sizes[256].save('upcast.ico',sizes=[(n,n) for n in sizes],append_images=[sizes[n] for n in sizes if n!=256])
# Preview sheet on dark and light backgrounds.
sheet=Image.new('RGBA',(720,360),(30,30,30,255))
light=Image.new('RGBA',(720,140),(236,236,236,255)); sheet.paste(light,(0,220))
sheet=Image.new('RGBA',(760,300),(30,30,30,255)); sheet.paste(Image.new('RGBA',(760,100),(236,236,236,255)),(0,200))
x=20
for n in [128,64,48,32,16]:
    sheet.alpha_composite(sizes[n],(x,30)); 
    if n<=64: sheet.alpha_composite(sizes[n],(x,215))
    x+=n+40
sheet.alpha_composite(sizes[256].resize((160,160),Image.NEAREST),(580,20))
sheet.save('preview.png'); print('ok')
