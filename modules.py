"""What is built: units in link order, times (from the originals), libraries."""
LIBS = ['cw32mti', 'import32', 'wgserver', 'galgsbl']
SUPPORT = ['ANXLOALK', 'ANXGFLNK', 'HOTLINK', 'ANXACT', 'NOREG']    # of the modules that belong to the hotel

def addon(name, compiled, linked, **more):
    return dict(dict(product='anxhotel-nt', dll=f'{name}.DLL', units=SUPPORT + [name.upper()], messages=[name.upper()],
                     compiled='1998-06-12 ' + compiled, linked='1998-06-12 ' + linked, libs=LIBS), **more)

NT = {
    'anxglfix': dict(product='anxhotel-nt', dll='anxglfix.DLL', units=['ANXGLFIX', 'THUNK'],
                     compiled='1998-03-22 16:36:26', linked='1998-03-22 16:36:32', libs=['cw32mti', 'import32', 'wgserver']),
    'anxhdice': addon('anxhdice', '13:15:40', '13:15:42'),
}
NT['anxhfolo'] = addon('anxhfolo', '13:17:10', '13:17:12')
NT['anxh8bal'] = addon('anxh8bal', '13:16:03', '13:16:06')
OWNCODE = SUPPORT[:-1]                                             # modules with a product number of their own
def product(name, compiled, linked, **more): return addon(name, compiled, linked, **{'units': OWNCODE + [name.upper()], **more})
NT['anxhyaht'] = product('anxhyaht', '13:18:34', '13:18:36')
NT['anxhsbox'] = addon('anxhsbox', '13:17:30', '13:17:32')
NT['anxhonel'] = addon('anxhonel', '13:32:36', '13:32:38')
NT['anxhsoli'] = product('anxhsoli', '13:31:20', '13:31:22')
NT['anxhgraf'] = product('anxhgraf', '13:23:02', '13:23:04')
NT['anxhacts'] = product('anxhacts', '13:30:16', '13:30:18', units=OWNCODE + ['ANXHACTS', 'ANXFE2'])
NT['anxfed2'] = addon('anxfed2', '13:09:19', '13:09:26', units=['ANXFED2', 'ANXLOALK', 'ANXGFLNK', 'ANXACT', 'ANXKEY'], libs=LIBS + ['galme'])
NT['anxhotel'] = addon('anxhotel', '13:53:12', '13:53:16', units=['ANXLOALK', 'ANXGFLNK', 'ANXACT', 'ANXFE2', 'ANXHOTEL', 'ANXHEDIT', 'ANXHAPI'])

GLOBALS = ['ANXLOALK', 'ANXGFLNK', 'ANXACT']
def globs(name, compiled, linked, **more):
    return dict(dict(product='anxglob-nt', dll=f'{name}.DLL', units=[name.upper()] + GLOBALS, messages=[name.upper()],
                     compiled=compiled, linked=linked, libs=LIBS + ['galalias']), **more)
NT['glfix'] = dict(NT['anxglfix'], product='anxglob-nt')
NT['anxteleg'] = globs('anxteleg', '1998-05-08 14:29:18', '1998-05-08 14:29:20', libs=LIBS)
NT['anxunote'] = globs('anxunote', '1998-04-12 03:37:25', '1998-04-12 03:37:28', libs=LIBS)
NT['anxglob'] = globs('anxglob', '1999-01-19 18:16:05', '1999-01-19 18:16:08',
                      units=['ANXGLOB', 'ANXLOALK', 'ANXGENLK', 'ANXACT'])

# HOTELeconference 1.09 for Worldgroup DOS: every unit of a module was compiled within one second, or shows no time
FREE = ['ANXACT', 'ANXLOALK', 'HOTLINK', 'ANXGFLNK']                 # modules that come with the hotel
SOLD = ['ANXACT', 'ANXLOALK', 'ANXGFLNK', 'HOTLINK']                 # modules with a product number of their own
def addon(name, compiled, support=FREE): return dict(units=support + [name], messages=[name], compiled='1997-02-07 ' + compiled)

DOS = {
    'ANXGLFIX': dict(units=['ANXGLFIX'], compiled='1996-08-01 22:25:10', libs=r'L:\GALIMP'),
    'ANXHDICE': addon('ANXHDICE', '14:34:43'),
    'ANXHFOLO': addon('ANXHFOLO', '14:35:08'),
    'ANXHONEL': addon('ANXHONEL', '14:36:36'),
    'ANXHSOLI': addon('ANXHSOLI', '14:40:41', SOLD),
    'ANXHYAHT': addon('ANXHYAHT', '14:41:22', SOLD),
    'ANXHGRAF': dict(units=['ANXHGRAF', 'HOTLINK', 'ANXACT', 'ANXLOALK', 'ANXGFLNK', 'DATUTILS'], messages=['ANXHGRAF'], compiled='1997-02-07 14:35:53'),
    'ANXHACTS': dict(units=['ANXACT', 'FELINK', 'HOTLINK', 'ANXLOALK', 'ANXGFLNK', 'ANXHACTS'], messages=['ANXHACTS'], compiled='1997-02-07 14:33:48'),
    'ANXHOTEL': dict(units=['DATUTILS', 'ANXACT', 'FELINK', 'ANXLOALK', 'ANXGFLNK', 'ANXHEDIT', 'ANXHAPI', 'ANXHOTEL'], messages=['ANXHOTEL'], compiled='1997-02-07 14:30:09'),
    'ANXFEDIT': dict(units=['ANXFEDIT', 'ANXACT', 'ANXLOALK', 'ANXGFLNK', 'ANXKEY'], messages=['ANXFEDIT'], compiled='1996-08-05 01:29:07'),
}
