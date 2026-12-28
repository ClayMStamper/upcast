# Upcast logo v3: a solid mint tile (reads on dark and light taskbars), a dark phone,
# and a white arrow rising inside it. Drawn large and scaled down for each icon size.
from PIL import Image, ImageDraw
MINT=(94,232,210,255); MINT_HI=(130,242,224,255); DARK=(16,17,19,255); WHITE=(246,247,248,255)
def draw(S=1024):
    im=Image.new('RGBA',(S,S),(0,0,0,0)); d=ImageDraw.Draw(im)
    u=S/32
    d.rounded_rectangle((0,0,S-1,S-1),radius=int(7*u),fill=MINT)
    # phone
    d.rounded_rectangle((9*u,4*u,23*u,28*u),radius=int(3.2*u),fill=DARK)
    # arrow: head + shaft
    d.polygon([(16*u,7.5*u),(21.2*u,13.6*u),(18.1*u,13.6*u),(18.1*u,23.5*u),(13.9*u,23.5*u),(13.9*u,13.6*u),(10.8*u,13.6*u)],fill=WHITE)
    d.rounded_rectangle((14*u,25.2*u,18*u,26.1*u),radius=int(0.45*u),fill=(70,74,80,255))  # home bar
    return im
big=draw()
sizes=[256,128,64,48,40,32,24,20,16]
imgs={n:big.resize((n,n),Image.LANCZOS) for n in sizes}
for n in (256,64,32,16): imgs[n].save(f'upcast-{n}.png')
imgs[256].save('upcast.ico',sizes=[(n,n) for n in sizes],append_images=[imgs[n] for n in sizes if n!=256])
sheet=Image.new('RGBA',(760,300),(32,32,32,255)); sheet.paste(Image.new('RGBA',(760,100),(236,236,236,255)),(0,200))
x=20
for n in [128,64,48,32,24,16]:
    sheet.alpha_composite(imgs[n],(x,30))
    if n<=64: sheet.alpha_composite(imgs[n],(x,215))
    x+=n+36
sheet.save('preview.png'); print('ok')
