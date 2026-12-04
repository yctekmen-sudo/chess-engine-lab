import ctypes as C, json
U=C.c_uint64; I=C.c_int32; H=C.c_void_p; S=C.c_char_p
class Position(C.Structure):
    _fields_=[('struct_size',U),('schema_major',U),('schema_minor',U),('bitboards',U*12),('side_to_move',U),('castling_rights',U),('en_passant_square',U),('halfmove_clock',U),('fullmove_number',U)]
class Api(C.Structure):
    _fields_=[('struct_size',U),('major',U),('minor',U)]+[(s,H) for s in ('info','schema','create','config','evaluate','destroy')]

def snapshot(fen):
    board,turn,castle,ep,half,full=fen.split();p=Position();p.struct_size=C.sizeof(p);p.schema_major=1;p.side_to_move=int(turn=='b');p.castling_rights=sum(1<<i for i,c in enumerate('KQkq') if c in castle);p.en_passant_square=(ord(ep[0])-97+8*(int(ep[1])-1)) if ep!='-' else 2**64-1;p.halfmove_clock=int(half);p.fullmove_number=int(full)
    for rank,row in enumerate(board.split('/')):
        file=0
        for c in row:
            if c.isdigit():file+=int(c)
            else:p.bitboards['PNBRQKpnbrqk'.index(c)] |= 1 << (8*(7-rank)+file);file+=1
        assert file==8
    return p

def verify(lib,ev):
    d=C.CDLL(str(lib));api=Api();err=C.create_string_buffer(1024);get=d.chess_evaluator_get_api;get.argtypes=[U,U,H,U,H,U];get.restype=I;assert get(2,0,C.byref(api),C.sizeof(api),err,len(err))==0,err.value
    create=C.CFUNCTYPE(I,S,U,C.POINTER(H),H,U)(api.create); evaluate=C.CFUNCTYPE(I,H,C.POINTER(Position),C.POINTER(I),H,U)(api.evaluate);destroy=C.CFUNCTYPE(None,H)(api.destroy)
    oracle_reference={'rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1': 42, 'rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR b KQkq - 0 1': 3, 'r3k2r/p1ppqpb1/bn2pnp1/3PN3/1p2P3/2N2Q1p/PPPBBPPP/R3K2R w KQkq - 0 1': -240, '8/2p5/3p4/KP5r/1R3p1k/8/4P1P1/8 b - - 0 1': -86, '4k3/8/8/3pP3/8/8/8/4K3 w - d6 0 20': 12, 'Q3k3/8/8/8/8/8/8/4K3 b - - 0 1': -52}
    h=H();assert create(b'{}',2,C.byref(h),err,len(err))==0,err.value
    fens=['rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1','rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR b KQkq - 0 1','r3k2r/p1ppqpb1/bn2pnp1/3PN3/1p2P3/2N2Q1p/PPPBBPPP/R3K2R w KQkq - 0 1','8/2p5/3p4/KP5r/1R3p1k/8/4P1P1/8 b - - 0 1','4k3/8/8/3pP3/8/8/8/4K3 w - d6 0 20','Q3k3/8/8/8/8/8/8/4K3 b - - 0 1']
    records=[]
    try:
        for f in fens:
            p=snapshot(f);s=I();ref=oracle_reference[f];expected=ref*(-1 if p.side_to_move else 1)
            for _ in range(3):
                assert evaluate(h,C.byref(p),C.byref(s),err,len(err))==0,err.value;assert s.value==expected,(f,s.value,expected)
            records.append(dict(fen=f,upstream_stm=ref,adapter_white_cp=s.value))
        assert records[0]['adapter_white_cp']==42,records[0]
        p=snapshot(fens[0]);p.bitboards[5]=0;s=I(123);assert evaluate(h,C.byref(p),C.byref(s),err,len(err))!=0 and s.value==123
    finally:destroy(h)
    (ev/'oracle.json').write_text(json.dumps(records,indent=2))
