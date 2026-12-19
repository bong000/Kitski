#pragma once
namespace DataFormats {
using Table=vector<Args>;
using Json=nlohmann::ordered_json;
static Str escape(const Str& s){
    Str out;
    for(auto c:s){
        if(c=='<')out+=L"&lt;";
        else if(c=='>')out+=L"&gt;";
        else if(c=='&')out+=L"&amp;";
        else if(c>=32||c=='\n'||c=='\t'||c=='\r')out+=c;
    }
    return out;
}
static Str read(Path path){
    constexpr size_t limit=16*1024*1024;
    require(fs::file_size(path)<=limit,L"Choose a text file under 16 MB.");
    return readText(path,limit);
}
static void html(Path source,Path dest,bool markdown){
    wistringstream in(read(source));Str line,body=L"<!doctype html><meta charset=\"utf-8\"><body>";
    bool code=false;
    while(getline(in,line)){
        if(!line.empty()&&line.back()=='\r')line.pop_back();
        if(markdown&&(line.rfind(L"~~~",0)==0||line.rfind(L"\x60\x60\x60",0)==0)){body+=code?L"</pre>":L"<pre>";code=!code;continue;}
        if(code){body+=escape(line)+L"\n";continue;}
        Str tag=L"p";
        if(markdown){
            auto k=line.find_first_not_of('#');
            if(k>0&&k<=6&&line[k]==' '){tag=L"h"+to_wstring(k);line.erase(0,k+1);}
            if(line.rfind(L"- ",0)==0||line.rfind(L"* ",0)==0)line.replace(0,1,L"\u2022");
        }
        body+=L"<"+tag+L">"+escape(line)+L"</"+tag+L">\n";
    }
    writeText(dest,body+(code?L"</pre>":L"")+L"</body>");
}
static Table parse(const Str& s,wchar_t sep){
    Table rows;Args row;Str field;bool quoted=false,closed=false;size_t cells=0;
    for(size_t i=0;i<=s.size();++i){
        if(!(i%65536))checkpoint();
        if(i==s.size()&&row.empty()&&field.empty()&&(!i||s[i-1]=='\n'||s[i-1]=='\r'))break;
        auto c=i==s.size()?L'\n':s[i];
        if(closed)require(c==sep||c=='\r'||c=='\n',L"Unexpected characters after a quoted field.");
        if(quoted){
            if(c!='"')field+=c;
            else if(i+1<s.size()&&s[i+1]=='"'){field+=c;++i;}
            else {quoted=false;closed=true;}
        }else if(c=='"'&&field.empty())quoted=true;
        else if(c==sep||c=='\n'||c=='\r'){
            require(++cells<=500000&&row.size()<16384,L"The table is too large.");
            closed=false;row.push_back(std::move(field));field.clear();
            if(c!=sep){
                rows.push_back(std::move(row));row.clear();
                if(c=='\r'&&i+1<s.size()&&s[i+1]=='\n')++i;
            }
        }else field+=c;
    }
    require(!quoted&&!rows.empty(),L"Check the table for missing data or unmatched quotes.");
    return rows;
}
static Table objects(const Str& source){
    size_t count=0;set<string> fields;
    auto data=Json::parse(utf8(source),[&](int depth,Json::parse_event_t event,Json& value){
        using Event=Json::parse_event_t;
        if(event==Event::object_start)fields.clear();
        if(event==Event::key)require(fields.insert(value.get<string>()).second,L"Duplicate JSON field.");
        if(event==Event::value||event==Event::object_start||event==Event::array_start){
            if(!(count%2048))checkpoint();
            require(++count<=1000001,L"The table is too large.");
        }
        require(depth<=2,L"Choose an array of flat JSON objects.");return true;
    });
    require(data.is_array()&&!data.empty(),L"Choose a JSON array of records.");
    Table rows(1);map<string,size_t> keys;
    for(auto& item:data){
        require(item.is_object(),L"Each row must be an object.");
        for(auto it=item.begin();it!=item.end();++it){
            require(it.value().is_primitive(),L"Nested fields cannot fit in a table.");
            if(keys.emplace(it.key(),keys.size()).second)rows[0].push_back(wide(it.key()));
        }
        require(keys.size()<=16384&&keys.size()<=500000/data.size(),L"The table is too large.");
    }
    require(!keys.empty(),L"No fields found.");
    for(auto& item:data){
        Args row(keys.size());
        for(auto it=item.begin();it!=item.end();++it)if(!it->is_null())
            row[keys.at(it.key())]=wide(it->is_string()?it->get<string>():it->dump());
        rows.push_back(std::move(row));
    }
    return rows;
}
static void workbook(const Table& rows,Path dest){
    Temp t(dest.parent_path());auto d=t.root;
    fs::create_directories(d/L"_rels");fs::create_directories(d/L"xl/_rels");fs::create_directories(d/L"xl/worksheets");
    writeText(d/L"[Content_Types].xml",LR"(<Types xmlns="http://schemas.openxmlformats.org/package/2006/content-types"><Default Extension="rels" ContentType="application/vnd.openxmlformats-package.relationships+xml"/><Override PartName="/xl/workbook.xml" ContentType="application/vnd.openxmlformats-officedocument.spreadsheetml.sheet.main+xml"/><Override PartName="/xl/worksheets/sheet1.xml" ContentType="application/vnd.openxmlformats-officedocument.spreadsheetml.worksheet+xml"/></Types>)");
    auto rel=[](Str type,Str target){return LR"(<Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships"><Relationship Id="r1" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/)"+type+L"\" Target=\""+target+L"\"/></Relationships>";};
    writeText(d/L"_rels/.rels",rel(L"officeDocument",L"xl/workbook.xml"));
    writeText(d/L"xl/_rels/workbook.xml.rels",rel(L"worksheet",L"worksheets/sheet1.xml"));
    writeText(d/L"xl/workbook.xml",LR"(<workbook xmlns="http://schemas.openxmlformats.org/spreadsheetml/2006/main" xmlns:r="http://schemas.openxmlformats.org/officeDocument/2006/relationships"><sheets><sheet name="Data" sheetId="1" r:id="r1"/></sheets></workbook>)");
    ofstream out(d/L"xl/worksheets/sheet1.xml",ios::binary);
    out<<R"(<worksheet xmlns="http://schemas.openxmlformats.org/spreadsheetml/2006/main"><sheetData>)";
    for(auto& row:rows){
        checkpoint();out<<"<row>";
        for(auto& s:row){
            require(s.size()<=32767,L"A cell exceeds the Excel text limit.");
            out<<"<c t=\"inlineStr\"><is><t xml:space=\"preserve\">"<<utf8(escape(s))<<"</t></is></c>";
        }
        out<<"</row>";
    }
    out<<"</sheetData></worksheet>";out.close();
    auto zip=d/L"table.zip";
    require(out&&!run(L"tar",{L"-a",L"-cf",zip,L"-C",d,L"[Content_Types].xml",L"_rels",L"xl"}),L"Cannot create workbook.");
    fs::rename(zip,dest);
}
static void table(Path source,Path dest,Str op){
    auto ext=lower(source.extension().wstring());
    auto rows=ext==L".json"?objects(read(source)):parse(read(source),ext==L".tsv"?'\t':',');
    if(op==L"XLSX"){workbook(rows,dest);return;}
    ofstream out(dest,ios::binary);
    if(op==L"JSON"){
        require(rows.size()>1,L"Include a data row after the column names.");
        set<Str> seen;
        for(auto& k:rows.front())require(!k.empty()&&seen.insert(k).second,L"Use unique column headers.");
        out<<"[\n";
        for(size_t i=1;i<rows.size();++i){
            checkpoint();auto& row=rows[i];require(row.size()==rows[0].size(),L"Check the column count in row "+to_wstring(i+1));
            string item="{";
            for(size_t j=0;j<row.size();++j){
                if(j)item+=',';
                item+=Json(utf8(rows[0][j])).dump()+":"+Json(utf8(row[j])).dump();
            }
            if(i>1)out<<",\n";
            out<<item<<"}";require(out.tellp()<64000000,L"The JSON output exceeds 64 MB.");
        }
        out<<"\n]";
    }else{
        for(auto& row:rows){
            checkpoint();bool first=true;
            for(auto& s:row){
                if(!first)out<<(op==L"CSV"?',':'\t');
                first=false;out<<'"';
                auto k=s.find_first_not_of(L" \t\r\n");
                if(k!=Str::npos&&Str(L"=+-@").find(s[k])!=Str::npos&&s.find_first_not_of(L"+-0123456789.eE")!=Str::npos)out<<"'";
                for(char c:utf8(s)){if(c=='"')out<<'"';out<<c;}
                out<<'"';
            }
            out<<"\r\n";
        }
    }
    out.close();require(bool(out),L"Could not write table.");
}
}
