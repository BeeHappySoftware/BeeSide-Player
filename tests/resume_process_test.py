# Local-only integration test: interrupt, exit, restart and verify every byte.
import http.server, threading, tempfile, pathlib, subprocess, time, sys
payload=bytes(range(256))*8192
ranges=[]
class Handler(http.server.BaseHTTPRequestHandler):
    def do_GET(self):
        start=0
        if self.headers.get('Range'):
            assert self.headers.get('If-Range')=='"fixture-v1"'
            start=int(self.headers['Range'].split('=')[1].split('-')[0]); ranges.append(start)
        self.send_response(206 if start else 200)
        self.send_header('ETag','"fixture-v1"'); self.send_header('Content-Length',str(len(payload)-start))
        if start:self.send_header('Content-Range',f'bytes {start}-{len(payload)-1}/{len(payload)}')
        self.end_headers()
        try:
            for pos in range(start,len(payload),16384):
                self.wfile.write(payload[pos:pos+16384]);self.wfile.flush();time.sleep(.005)
        except (BrokenPipeError,ConnectionResetError): pass
server=http.server.ThreadingHTTPServer(('127.0.0.1',0),Handler)
threading.Thread(target=server.serve_forever,daemon=True).start()
try:
    with tempfile.TemporaryDirectory() as work:
        path=pathlib.Path(work)/'audio';url=f'http://127.0.0.1:{server.server_port}/episode'
        subprocess.run([sys.argv[1],url,str(path),'cancel'],check=True)
        assert not path.exists() and pathlib.Path(str(path)+'.part.resume').exists()
        subprocess.run([sys.argv[1],url,str(path),'finish'],check=True)
        assert ranges and ranges[0]>0 and path.read_bytes()==payload
        assert not pathlib.Path(str(path)+'.part.resume').exists()
        print('Cross-process resume verified')
finally:server.shutdown()
