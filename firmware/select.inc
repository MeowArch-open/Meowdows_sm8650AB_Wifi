// Only the ESP supplying the Windows loader. No marker, damaged content,
// unexpected size or I/O error selects the original ZC110 PCI description.
STATIC BOOLEAN H114Ax(EFI_HANDLE Dev){
  EFI_SIMPLE_FILE_SYSTEM_PROTOCOL *Fs=NULL;
  EFI_FILE_PROTOCOL *Root=NULL,*File=NULL;
  CHAR8 data[10]={0};
  UINTN len=sizeof(data);
  EFI_STATUS s;
  if(!Dev || EFI_ERROR(mOrigHandleProtocol(Dev,&gEfiSimpleFileSystemProtocolGuid,(VOID **)&Fs)) || !Fs)return FALSE;
  if(EFI_ERROR(Fs->OpenVolume(Fs,&Root)))return FALSE;
  s=Root->Open(Root,&File,L"\\ZH114.CFG",EFI_FILE_MODE_READ,0);
  if(!EFI_ERROR(s)){
    s=File->Read(File,&len,data);
    File->Close(File);
  }
  Root->Close(Root);
  return !EFI_ERROR(s) && len==8 && CompareMem(data,"ZH114-AX",8)==0;
}
