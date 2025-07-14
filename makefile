diskinfo: diskinfo.c
	gcc diskinfo.c -o diskinfo
disklist: disklist.c
	gcc disklist.c -o disklist
diskget: diskget.c
	gcc diskget.c -o diskget
diskput: diskput.c
	gcc diskput.c -o diskput
clean:
	rm -f diskinfo 
	rm -f disklist
	rm -f diskget
	rm -f diskput